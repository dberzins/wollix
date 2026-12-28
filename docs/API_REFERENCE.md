# API Reference

Complete reference for every public function, struct, enum, and macro in
Wollix: a header-only, immediate-mode UI toolkit for C11 that includes a
text editor, with backends for Raylib, SDL3 and the web.

> **Header files:**
> - `wollix.h` — core library (include with `#define WOLLIX_IMPLEMENTATION` in exactly one translation unit)
> - `wollix_raylib.h` — Raylib backend adapter
> - `wollix_sdl3.h` — SDL3 backend adapter
> - `wollix_wasm.h` — bare WASM32 backend adapter and page-pool allocator helpers
> - `wollix_editor.h` — `wlx_editor` extension header (include after `wollix.h`)

> **Related docs:**
> - [LAYOUT_MODEL.md](LAYOUT_MODEL.md)
> - [LINE_RUN_MODEL.md](LINE_RUN_MODEL.md)
> - [EDITOR_MODEL.md](EDITOR_MODEL.md)
> - [UNDO_MODEL.md](UNDO_MODEL.md)
> - [SENTINEL.md](SENTINEL.md)
> - [CORE_PATTERNS_GUIDE.md](CORE_PATTERNS_GUIDE.md)
> - [PERFORMANCE_DIAGNOSTICS.md](PERFORMANCE_DIAGNOSTICS.md)

> **Option tables:** the Default column shows the value the option struct
> holds. When the call resolves that value as it runs, the value it takes
> follows in parentheses: `WLX_UNSET` (10) is a field left unset that the
> call treats as 10. See [SENTINEL.md](SENTINEL.md) for the sentinels.

---

## Table of Contents

1. [Feature Flags](#feature-flags)
2. [Types — Geometry & Color](#types--geometry--color)
3. [Types — Backend](#types--backend)
4. [Types — Enums](#types--enums)
5. [Types — Input](#types--input)
6. [Types — Interaction](#types--interaction)
7. [Types — Layout](#types--layout)
8. [Types — Persistent State](#types--persistent-state)
9. [Types — Theme](#types--theme)
10. [Types — Context](#types--context)
11. [Error Reporting](#error-reporting)
12. [Frame Lifecycle](#frame-lifecycle)
13. [Layout API](#layout-api)
14. [Grid API](#grid-api)
15. [Slot Size Macros](#slot-size-macros)
16. [Interaction & State](#interaction--state)
17. [Input Queries](#input-queries)
18. [Utility Functions](#utility-functions)
19. [Widget — `wlx_widget`](#widget--wlx_widget)
20. [Widget — `wlx_label`](#widget--wlx_label)
21. [Widget — `wlx_button`](#widget--wlx_button)
22. [Widget — `wlx_checkbox`](#widget--wlx_checkbox)
23. [Widget — `wlx_inputbox`](#widget--wlx_inputbox)
24. [Widget — `wlx_editor`](#widget--wlx_editor)
25. [Widget — `wlx_slider`](#widget--wlx_slider)
26. [Widget — `wlx_stepper`](#widget--wlx_stepper)
27. [Widget — `wlx_separator`](#widget--wlx_separator)
28. [Widget — `wlx_progress`](#widget--wlx_progress)
29. [Widget — `wlx_toggle`](#widget--wlx_toggle)
30. [Widget — `wlx_radio`](#widget--wlx_radio)
31. [Widget — `wlx_scroll_panel`](#widget--wlx_scroll_panel)
32. [List Clipper — `wlx_list_clipper`](#list-clipper--wlx_list_clipper)
33. [Compound Widget — `wlx_split`](#compound-widget--wlx_split)
34. [Compound Widget — `wlx_panel`](#compound-widget--wlx_panel)
35. [Overlay — `wlx_overlay`](#overlay--wlx_overlay)
36. [Widget — `wlx_dropdown`](#widget--wlx_dropdown)
37. [Widget — `wlx_tooltip_for`](#widget--wlx_tooltip_for)
38. [Compound Widget — `wlx_menu`](#compound-widget--wlx_menu)
39. [Shared Option Field Macros](#shared-option-field-macros)
40. [Calling from C++](#calling-from-c)
41. [Theme Presets](#theme-presets)
42. [Backend — Raylib](#backend--raylib)
43. [Backend — SDL3](#backend--sdl3)
44. [Backend — WASM](#backend--wasm)
45. [Performance Diagnostics](#performance-diagnostics)

---

## Feature Flags

### `WLX_SLOT_SINGLE_PASS_CLAMP`

```c
// #define WLX_SLOT_SINGLE_PASS_CLAMP   // define before including wollix.h
```

Opt out of slot min/max redistribution and use the simpler O(n) single-pass
clamp. With the opt-out, surplus/deficit from a clamped slot is **not** handed
back to its siblings, so a clamped slot may leave a gap or overflow when min/max
fires.

**Default (undefined):** iterative freeze-and-redistribute — surplus/deficit
from clamped slots is redistributed among unfrozen siblings so that
`offsets[count] == total` (no gaps or overflow). Redistribution works on the
exact clamped sizes and snaps the boundaries once, so a clamped slot lands
within one pixel of its bound. Note this cannot remove a physical overflow
when fixed + min sizes already exceed the container; contain that with an
opt-in layout `.clip`.

---

### `WLX_PERF`

```c
// #define WLX_PERF   // define before including wollix.h
```

Enables the opt-in performance diagnostics API.

When defined, Wollix emits:

- `WLX_Perf_*` core snapshot types in `wollix.h`
- `wlx_perf_set_timer`, `wlx_perf_get_last_frame`, and `wlx_perf_reset`
- backend-specific snapshot types in `wollix_raylib.h`, `wollix_sdl3.h`, and
    `wollix_wasm.h`

If no timer is installed, timing fields remain zero and `timer_available` is
`false`, but command, text, arena, and allocator counters still work.

For benchmark commands and metric interpretation, see
[PERFORMANCE_DIAGNOSTICS.md](PERFORMANCE_DIAGNOSTICS.md).

### `WLX_FRAME_CHECK`

```c
// #define WLX_FRAME_CHECK   // define before including wollix.h
```

Checks the frame requests behind [`wlx_frame_delay`](#wlx_frame_delay). A
loop that waits on that value draws a frame only when input arrives or a
request comes due, so a picture that changes at any other time is never
shown. With this defined, the core keeps what each frame drew and reports
a frame that drew something new although no input arrived and no request
was due.

- **Run it with frames drawn continuously.** In such a build
  `wlx_raylib_wait_frame` and `wlx_sdl3_wait_frame` return at once and
  `wlx_wasm_schedule_frame` always asks for the next frame, so an
  application that calls a helper needs no other change. Each frame is
  then judged as the waiting loop would have seen it.
- **The report** goes through [`WLX_ERROR_PRINT`](#wlx_error_print), once
  per place, for up to 32 places. It names the first draw call that
  differs from the previous frame's: its position in the frame, its kind,
  its rectangle, and whether it differs, is new or is gone.
- **The usual cause** is a timer or an animation that does not call
  `wlx_request_frame` or `wlx_request_frame_after` on every frame it is
  pending.
- **Not judged:** a frame whose root rect or content scale changed (the
  window event that brought it wakes a waiting loop), and the first
  frame.
- **Can be reported though nothing is stale:** a frame that a window event
  other than a resize or a scale change brought, and in which the
  application changed its picture for that event. An application that
  dims its UI when the window loses focus is the usual case: the loop
  that waits wakes for the focus event and draws the dimmed frame, but
  the core sees no input and no request behind it.
- **Not caught:** a picture that changes on every frame, such as a
  frame-rate label. Each such frame asks for the next, so the application
  never rests, and there is no stale picture to report.

It is independent of `WLX_DEBUG` and `WLX_PERF`, and its records are
allocated only in such a build. Define it the same way in every
translation unit of a program.

### `WLX_ERROR_PRINT`

```c
// #define WLX_ERROR_PRINT(msg) my_log_line(msg)   // define before including wollix.h
```

Where wollix's diagnostic lines go. A contract error with no handler
installed (see [Error Reporting](#error-reporting)), a `WLX_HARD_ASSERT` and
`WLX_UNREACHABLE` all print through it, one NUL-terminated line per call
with no trailing newline in the argument. The default writes the line and a
newline to `stderr`. The bare-WASM shim (`web/wlx_libc_shim.h`) defines it
as `puts`, which the host logs to the browser console, so diagnostics are
visible on the Pages site; an embedded target with a UART defines it the
same way.

### `WLX_CONTENT_SCALE_MIN`, `WLX_CONTENT_SCALE_MAX`

```c
// #define WLX_CONTENT_SCALE_MIN 0.25f   // define before including wollix.h
// #define WLX_CONTENT_SCALE_MAX 8.0f
```

The range a backend's `get_content_scale` value must lie in. A value
outside it (or NaN) reports `WLX_ERR_BACKEND_ANSWER` from `wlx_begin` and
the frame runs at 1.0. Floats, so they are checked at run time, not by
the preprocessor.

### `WLX_ERROR_SITES_MAX`

```c
// #define WLX_ERROR_SITES_MAX 32   // define before including wollix.h
```

How many distinct contract-error sites the default handler prints before it
goes quiet (a site is the error code plus the caller and layout locations).
After that many it prints one "further error sites suppressed" line and
nothing new. An installed handler and `wlx_error_count` are never
throttled.

---

## Types — Geometry & Color

### `WLX_Rect`

```c
typedef struct {
    float x, y, w, h;
} WLX_Rect;
```

Axis-aligned rectangle used for all layout rects, widget rects, and scissor
regions.

### `WLX_Color`

```c
// With Raylib:
typedef Color WLX_Color;

// Without Raylib:
typedef struct {
    uint8_t r, g, b, a;
} WLX_Color;
```

RGBA color. Fields are `r`, `g`, `b`, `a` — each 0–255. When all four are 0
(`{0,0,0,0}`), widget code treats it as a sentinel meaning "use theme default."

### `WLX_RGBA(r, g, b, a)`

```c
#define WLX_RGBA(r, g, b, a) ((WLX_Color){ (r), (g), (b), (a) })
```

Construct a `WLX_Color` literal. In C it is a compound literal: an
expression, not a constant expression, so an object with static storage
duration (a file-scope or `static` table) takes the plain brace form
`{ r, g, b, a }` instead; gcc and clang accept the literal there as an
extension, MSVC does not. In C++ the macro expands to a brace-initialised
prvalue and either form is fine.

### `WLX_Texture`

```c
// With Raylib:
typedef Texture2D WLX_Texture;

// Without Raylib:
typedef struct {
    uintptr_t handle;
    int width, height;
} WLX_Texture;
```

Opaque texture handle passed to `draw_texture`. Backend-specific.

### Color Constants

| Macro | Value |
|-------|-------|
| `WLX_WHITE` | `{255, 255, 255, 255}` |
| `WLX_BLACK` | `{0, 0, 0, 255}` |
| `WLX_LIGHTGRAY` | `{200, 200, 200, 255}` |

---

## Types — Backend

### Coordinate space

One Wollix unit is a **logical pixel**. Every `WLX_Rect`, every length in
an option or theme field (padding, border width, radius, thickness,
scrollbar width, tile size), every `font_size`, the root rect passed to
`wlx_begin` and the mouse position in `WLX_Input_State` are in units. The
backend maps units to device pixels by its **content scale**, the number
of device pixels one unit occupies: 2.0 on a 2x display, 1.5 at a 150%
setting, 1.0 when the window is not high-density. At 1.0 a unit is a
device pixel.

The core learns the scale through the optional
`WLX_Backend.get_content_scale` callback (NULL means 1.0), samples it once
per frame in `wlx_begin`, and uses it for exactly two things: slot
boundaries and the gaps between slots snap to the device-pixel grid instead
of the unit grid, the boundaries measured from each layout's origin (at 1.0
the two grids are the same and the result is bit-identical), and
[`wlx_content_scale`](#wlx_content_scale) reports it to the application.
Origins (padding, alignment, the scroll offset) are not snapped, so at 1.5
a padding of 5 units puts the boundaries inside it on half device pixels.
Nothing else in the core reads it: no unit constant is multiplied, and
text sizes stay in units.

Centring leaves text on a half pixel whenever a slot and its line differ in
parity, at 1.0 too, and vertical centring is the default. The core passes
`draw_text` that position and the backend rounds it: Raylib and SDL3 start each
run on the whole device pixel at or before it, and the browser draws text
between pixels itself. A caret, a selection and an underline are shapes and keep
the fraction, so they can sit up to a pixel off the text.

Where the content scale comes from:

| Backend | Source | Root rect helper |
|---|---|---|
| Raylib | `GetWindowScaleDPI().x` under `FLAG_WINDOW_HIGHDPI` (1.0 without it; always on macOS), the scale Raylib's own scissor and resize paths apply | `wlx_raylib_root_rect()` |
| SDL3 | `SDL_GetWindowDisplayScale(window)`, re-read every frame | `wlx_sdl3_root_rect()` |
| WASM | `window.devicePixelRatio` from the host | the frame call's CSS-pixel size |

Size the root with the helper for the backend you use: the older recipe
(`GetRenderWidth` / `SDL_GetRenderOutputSize`) returns the framebuffer in
pixels, which is twice the drawable space on a 2x display.

### `WLX_Font`

```c
typedef uintptr_t WLX_Font;
#define WLX_FONT_DEFAULT ((WLX_Font)0)
```

Opaque font identifier. `0` (`WLX_FONT_DEFAULT`) means use the backend's
default font, or the theme's font if set.

### `WLX_Text_Style`

```c
typedef struct {
    WLX_Font  font;      // 0 -> backend default font
    int      font_size;  // 0 -> resolve from theme
    WLX_Color color;     // {0} -> resolve from theme foreground
    int      spacing;    // 0 -> natural backend spacing
} WLX_Text_Style;
```

Bundled text rendering parameters passed to backend `draw_text` and
`measure_text` callbacks. `spacing = 0` means natural backend spacing;
nonzero values are opt-in extra tracking. Fitted text helpers measure and emit
whole visible line/run ranges. When a backend provides the optional slice
callbacks, those ranges are passed as `(text, len)` byte spans; otherwise the
core falls back to temporary null-terminated strings.

### `WLX_Text_Overflow`

```c
typedef enum {
    WLX_TEXT_OVERFLOW_CUT = 0,   // stop after the last character that fits
    WLX_TEXT_OVERFLOW_ELLIPSIS,  // one line, and WLX_TEXT_ELLIPSIS where it is cut
} WLX_Text_Overflow;
```

What becomes of a text that does not fit its box: the `overflow` argument of
[`wlx_draw_text_in`](#wlx_draw_text_in) and the `.text_overflow` option of the widgets
([Text that does not fit](WIDGETS.md#text-that-does-not-fit-wlx_text_overflow_fields)).

`WLX_TEXT_ELLIPSIS` is the mark, `"..."` unless you define it before the implementation is
included.

### `WLX_TEXT_STYLE_DEFAULT`

```c
#define WLX_TEXT_STYLE_DEFAULT \
    ((WLX_Text_Style){ .font = WLX_FONT_DEFAULT, .font_size = 0, .color = {0}, .spacing = 0 })
```

Under `__cplusplus` it is the equivalent brace-initialised prvalue (see the
C++ path's literal helpers).

Text spacing support matrix for this slice:

| Backend / path | Status | Behavior |
|----------------|--------|----------|
| Raylib | Supported | The draw (`DrawTextEx`'s placement) and `MeasureTextEx` both honor `style.spacing` |
| SDL3 custom fonts | Supported on variant path | Backend-owned font variants apply `TTF_SetFontCharSpacing` once per `(font, size, spacing, content scale)` variant. If variant creation fails and the backend falls back to the shared base font, spacing is ignored. |
| SDL3 debug font | Unsupported | Ignores spacing in both draw and measure |
| WASM | Supported | The host applies it as canvas `letterSpacing` in both draw and measure, as one gap between characters (a measure is one gap shorter than the canvas reports, matching Raylib's `n - 1` gaps). The batched `measure_text_advances` fills nothing for spaced text, so the core measures each prefix through `measure_text`. A browser without `letterSpacing` ignores spacing in both |

### `WLX_Vertical_Metric`

```c
typedef enum {
    WLX_VMETRIC_LINE_HEIGHT = 0,
    WLX_VMETRIC_FONT_SIZE
} WLX_Vertical_Metric;
```

Selects the vertical centering basis used by fitted text helpers and the
widget-level `.vertical_metric` option. `WLX_VMETRIC_LINE_HEIGHT` (default)
uses the backend-reported line height, matching long-standing behavior.
`WLX_VMETRIC_FONT_SIZE` uses the font size (em box) and produces consistent
cap-height placement across backends whose reported line heights exceed the
font size (e.g. SDL3_ttf vs. Raylib's bitmap font).

### `WLX_Backend`

```c
#define WLX_BACKEND_CONTRACT_VERSION 3u

typedef struct {
    uint32_t contract_version;  // WLX_BACKEND_CONTRACT_VERSION
    void    *user;              // last argument of every callback; the core never reads it

    // ---- Required
    void (*draw_rect)(WLX_Rect rect, WLX_Color color, void *user);
    void (*draw_rect_lines)(WLX_Rect rect, float thick, WLX_Color color, void *user);
    void (*draw_rect_rounded)(WLX_Rect rect, float roundness, int segments, WLX_Color color, void *user);
    void (*draw_rect_rounded_lines)(WLX_Rect rect, float roundness, int segments, float thick, WLX_Color color, void *user);
    void (*draw_line)(float x1, float y1, float x2, float y2, float thick, WLX_Color color, void *user);
    void (*draw_text)(const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user);
    void (*measure_text)(const char *text, size_t len, WLX_Text_Style style, float *out_w, float *out_h, void *user);
    void (*draw_texture)(WLX_Texture texture, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user);
    void (*begin_scissor)(WLX_Rect rect, void *user);
    void (*end_scissor)(void *user);
    float (*get_frame_time)(void *user);

    // ---- Optional
    void (*draw_circle)(float cx, float cy, float radius, int segments, WLX_Color color, void *user);
    void (*draw_ring)(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color color, void *user);
    size_t (*measure_text_advances)(const char *text, size_t len, WLX_Text_Style style,
                                    const size_t *unit_ends, size_t unit_count,
                                    float *out_advances, void *user);      // optional
    void (*draw_shadow)(WLX_Rect rect, WLX_Color color, float offset_x, float offset_y,
                        float blur, int layers, float roundness, int rounded_segs, void *user); // optional
    void (*draw_glow)(WLX_Rect rect, WLX_Color color, float spread, int rings,
                      float roundness, int rounded_segs, void *user); // optional
    void (*draw_gradient_v)(WLX_Rect rect, WLX_Color top, WLX_Color bottom,
                            float roundness, int rounded_segs, void *user); // optional
    const char *(*clipboard_get)(void *user);                         // optional
    void (*clipboard_set)(const char *text, size_t len, void *user);  // optional
    void (*set_cursor)(WLX_Cursor_Shape shape, void *user);           // optional
    float (*get_content_scale)(void *user);                           // optional: device pixels per unit
    void (*set_text_input_area)(const WLX_Text_Input_Area *area, void *user); // optional: composition anchor
    void (*set_input_claims)(const WLX_Input_Claims *claims, void *user);    // optional: for a shared page
} WLX_Backend;
```

Function-pointer table that the library calls to perform all rendering and
time queries. The table lists the required callbacks first, then the
optional ones. All required pointers must be non-NULL; use
`wlx_backend_is_ready()` to verify the required set. Optional pointers may be
left as `NULL`.

**Contract v3.** Every callback takes a trailing `void *user`: the
table's own `user` member, passed by the core on every call and never
read by it, so an adapter can reach per-instance state instead of
file-scope globals (since v2, v0.9). The text pair takes byte spans:
`draw_text` and `measure_text` receive `(text, len)`, never NUL-terminated
at `len` and never `NULL` (an empty span is `("", 0)`), and
`measure_text` always receives non-NULL `out_w` and `out_h`.
`contract_version` must be
`WLX_BACKEND_CONTRACT_VERSION`; `wlx_begin` checks it with a
release-live `WLX_HARD_ASSERT`, because a table of another shape compiles
on compilers that only warn about the callback signatures and calling it
through these signatures is memory-unsafe. The in-tree adapters set the
version and pass `NULL`. A version 2 table migrates by renaming
`draw_text_slice` / `measure_text_slice` to `draw_text` / `measure_text`
(a table with only the NUL-terminated pair wraps it, copying each span
into a NUL-terminated buffer first) and setting `.contract_version`. An application that overrides individual
callbacks of an adapter-installed table must forward `user` unchanged and
must not repoint `backend.user`, which every other callback of the table
reads.

**Content scale.** `get_content_scale` is optional: a zero-initialised or
v1-shimmed table reports 1.0. The core calls it exactly once per frame
from `wlx_begin`, after the input handler. The value must lie in
`[WLX_CONTENT_SCALE_MIN, WLX_CONTENT_SCALE_MAX]` (0.25 to 8.0 by
default); anything else, NaN included, reports `WLX_ERR_BACKEND_ANSWER` and
the frame runs at 1.0. See [Coordinate space](#coordinate-space).

**Composition anchor.** `set_text_input_area` is optional: `NULL` means
the platform is never told, and the shim leaves it `NULL`. The core assembles a [`WLX_Text_Input_Area`](#wlx_text_input_area)
from the focused editable text widget's caret line (the inputbox, the
textarea, the editor; never a read-only or disabled one) and pushes it
from `wlx_end` **only when it changed**: `active` turns true when such a
widget takes focus, the line and cursor follow the caret, and one push
with `active` false follows the loss of focus. `active` follows focus
alone: the caret blinking off, a caret line scrolled out of view and an
empty buffer all keep it. The line stays inside the widget's text band (a
caret outside the band pins to the nearer edge) and the cursor inside the
line. Focus moving straight
from one text widget to another is a loss first: the push for that frame
is the inactive one, and the new widget's anchor follows on the next
frame, so the platform ends the leaving widget's composition before the
entering widget can receive one. An adapter starts the
platform's text input on the active edge (engaging the input method and,
on mobile, the keyboard), stops it on the inactive edge and drops any
composition string it still holds, and anchors the
candidate window at the caret on every call; the SDL3 adapter does
exactly this through `SDL_StartTextInputWithProperties`,
`SDL_StopTextInput` and `SDL_SetTextInputArea`, the web host by
focusing and placing its hidden text proxy. The anchor is in units
relative to the window, and a window move changes nothing in it, so the
core does not push; an adapter whose platform turned the anchor into a
screen position hands it over again itself (the SDL3 adapter does on
X11, after `SDL_EVENT_WINDOW_MOVED`). What an adapter keeps between
pushes belongs to the window it is bound to: binding a context to a new
window resets it and clears the core's last pushed anchor, so a field that
keeps its focus is anchored again on the next frame. Hosts without the
callback read the last pushed value with `wlx_text_input_area`. The table's
shape, this member included, is the v3 contract.

**Input claims.** `set_input_claims` is the table's last member and is
optional. It is for a platform whose application shares the page with other
content, such as the web host with its canvas in an iframe or beside other
HTML. Such a platform must decide, inside each key or wheel event, whether
to keep it from the page, and the frame that would use it runs later. So
the core says in advance what the next frame would do. At the end of each
frame it assembles a [`WLX_Input_Claims`](#wlx_input_claims) and pushes it
**only when it changed**:
- **Tab.** Whether the next Tab, and the next Shift+Tab, would stay inside.
  A Tab that steps to a Tab stop does, from no focus too (it lands on the
  first stop, Shift+Tab on the last). So does one an editor holding Tab, a
  composition, an open popup's own ring or a widget's request for the focus
  would take. So does one that a press held on a widget keeps off a text
  field: it goes nowhere, as on a whole page, so the press can finish. A
  Tab that would wrap past the last stop, or Shift+Tab past the first,
  would not, and neither would one with no stop at all, nor any Tab while
  `keyboard_away` is set (such a frame drops it).
- **The wheel.** For each of the four directions, whether a wheel that way
  would move a scrollable under the pointer. The scrollable is the one the
  wheel would reach first, and it must be at least half a unit short of
  its end that way. The innermost scrollable keeps the wheel at its end, so
  its direction is then closed.

The platform keeps from the page what is claimed and leaves the rest. An
adapter that installs the callback clears the core's last pushed value,
`ctx->input_claims.applied`, when it binds a context, and puts its platform
back on the zero claims, which claim nothing, so the two agree and the next
change is pushed. With the callback `NULL`, nothing is computed.

| Callback | Purpose |
|----------|---------|
| `draw_rect` | Fill a rectangle with a solid color |
| `draw_rect_lines` | Draw a rectangle outline with given thickness, inside the rect: the stroke's outer edge is the rect's edge, and a stroke too thick for the rect (`w` or `h` at most `2 * thick`) fills it. `thick` is at least 1, here and in the next two stroke callbacks: the core turns a thinner outline or line into one of 1 with its alpha scaled (0.3 → 1 at 30% opacity), and draws none at 0 or less |
| `draw_rect_rounded` | Fill a rounded rectangle |
| `draw_rect_rounded_lines` | Draw a rounded rectangle outline, inside the rect like `draw_rect_lines`. The corner keeps its outer radius (`roundness` times half the shorter side); the inner radius is that less `thick`, never below 0, so the stroke is `thick` wide on every side whatever the radius. The core never hands a fill and an outline the same edge: a fill under an opaque border stops at the border's centre line |
| `draw_circle` | Optional native circle fill; `NULL` falls back through rounded-rect drawing |
| `draw_ring` | Optional native ring draw, for the outline of a circle; `NULL` falls back through rounded-outline drawing. `inner_r` is never negative; `0` is a full disc |
| `draw_line` | Draw a line segment, `thick` wide with half on each side; `thick` is at least 1 |
| `draw_text` | Render a byte span `(text, len)` with its top-left corner at `(x, y)` in the given style; read exactly `len` bytes. `x` and `y` may fall between device pixels: a backend whose text has to start on a whole one floors them itself, and leaves a position that is on one already where it is, though its product with the scale can come back just under the pixel. Spacing behavior follows the support matrix above |
| `measure_text` | Measure a byte span `(text, len)`: write its width and line height to `out_w` and `out_h`, which are never `NULL`. Spacing behavior follows the support matrix above |
| `draw_texture` | Draw a texture from `src` rect to `dst` rect with a tint. A negative `src.h` draws the rows bottom up, and `src.y` is still the top edge of the region: `{ 0, 0, 64, -64 }` is a whole 64 px texture upside down. Only the height is ever negative, and only where the application asks for a flip |
| `begin_scissor` | Begin a rectangular clip region |
| `end_scissor` | End the current clip region |
| `get_frame_time` | Return frame delta in seconds. Called by the core exactly once per frame (in `wlx_begin`), which caches the value for every `wlx_frame_time` read — an adapter may measure elapsed time since its own previous call. The value is the real time since the previous frame: where the loop waits between frames the wait is part of it, because timers and frame requests are measured against it |
| `measure_text_advances` | Optional batched measure: fill the cumulative advance width of one run's prefixes at each core-supplied unit-end offset; `NULL` keeps the per-unit prefix-measure fallback (see below) |
| `draw_shadow` | Optional native drop shadow; `NULL` falls back to layered offset rounded rects. `color` already has effective opacity applied; `rect` is the un-grown element rect |
| `draw_glow` | Optional native outer glow; `NULL` falls back to concentric expanding rounded outlines. `color` already has effective opacity applied; `rect` is the un-grown element rect |
| `draw_gradient_v` | Optional native vertical two-stop gradient fill; `NULL` falls back to stacked solid bands. `top`/`bottom` already have effective opacity applied; `roundness = 0` means sharp |
| `clipboard_get` | Optional synchronous clipboard read: returns a borrowed NUL-terminated UTF-8 string valid until the next backend call; `NULL` hook makes paste a safe no-op |
| `clipboard_set` | Optional synchronous clipboard write: copies the byte slice out before returning; `NULL` hook makes copy/cut safe no-ops |
| `set_cursor` | Optional mouse-cursor shape: apply a `WLX_Cursor_Shape` (`WLX_CURSOR_ARROW`, `WLX_CURSOR_IBEAM`) to the platform cursor. The core resolves the shape from the widget under the pointer once per frame in `wlx_begin` and calls this **only when it changes**, so implementations are stateless one-liners; `NULL` leaves the platform cursor untouched |
| `get_content_scale` | Optional device pixels per unit (see **Content scale** above); `NULL` means 1.0 |
| `set_text_input_area` | Optional composition anchor: the focused editable text widget's caret line and caret offset, or inactive (see **Composition anchor** above). Pushed from `wlx_end` **only when it changes**: start or stop the platform's text input on the `active` edges and re-anchor its candidate window on every call; `NULL` never tells the platform |
| `set_input_claims` | Optional, for a platform that shares its page: whether the next frame would use a Tab, a Shift+Tab and a wheel in each direction (see **Input claims** above). Pushed from `wlx_end` **only when it changes**; `NULL` computes nothing |

Recorded text commands store `(bytes, len)`, and every text callback
receives a span: there is one text pair. A platform that draws or measures
NUL-terminated text copies the span first; Raylib's adapter does (its
codepoint decoder needs a C string), through `WLX_CStr_Tmp`, a stack buffer
with a heap fallback for long spans. Embedded NUL bytes are unsupported in
the public text model: the C-string entries (`wlx_draw_text`,
`wlx_measure_text`) end at the first NUL, and a span passed to the `_slice`
entries reaches the backend as given.

**`measure_text_advances` contract.** The callback fills
`out_advances[i]` with the cumulative advance width in units of the run
prefix `[0, unit_ends[i])`, for every `i < unit_count`, and returns the
number of leading entries filled — a partial fill is valid; the core
falls back to per-unit prefix measures for the rest. The run
`(text, len)` is a single-style, single-line span with no tabs when tab
expansion is active (the core splits at tabs and applies next-tab-stop
rounding between segments itself). `unit_ends` is strictly increasing
with `unit_ends[unit_count - 1] == len`; the core derives the unit
policy (approximated grapheme clusters: combining marks, ZWJ sequences,
variation selectors and regional-indicator pairs join; malformed bytes
are one-byte units), so a backend never re-implements it — it walks its
own glyph or cluster geometry and reports the advance at (or snapped to
the nearest cluster edge after) each requested byte end, **in logical
byte order, laid out left to right**. Text geometry is logical-order:
every consumer maps a byte offset to a non-decreasing x and
back, so a backend fills advances in that order from the same shaped pass
it draws with. Reported advances must be non-decreasing; the core clamps
any other order (every unit edge inside the chunk collapses onto the
first value below it, so the run keeps one width and every caret offset
inside it lands on the same x) and, in `WLX_DEBUG` builds, reports the
chunk once as `WLX_ERR_BACKEND_ANSWER`, except under negative `spacing`,
where an additive backend's prefix widths may legitimately dip.
An application must not set a right-to-left or vertical shaping direction
on a font it hands to Wollix (see the SDL3 section). Requests are capped at
`WLX_TEXT_ADVANCES_CHUNK` units (default 256, `#ifndef`-overridable);
consecutive chunks of one line are spliced by adding the previous
chunk's final advance, so shaping context does not carry across a chunk
boundary — the same documented approximation class as a tab stop inside
a line. A backend's advances must be consistent with its own draw of
the same run, since advances are retained as caret, hit-test and fit
geometry against text drawn through `draw_text`; an application
that reshapes text styles (a font-size scale, say) does so through
`wlx_set_style_transform`, which the core applies before every text
callback, so the three paths cannot disagree. All three in-tree
adapters implement the callback (SDL3 requires SDL_ttf >= 3.3.0; older
builds simply stay on the fallback). See `docs/LINE_RUN_MODEL.md` §5
and §14 for where it sits in the pipeline.

### `wlx_set_style_transform`

```c
typedef WLX_Text_Style (*WLX_Style_Transform_Fn)(WLX_Text_Style style, void *user);
WLXDEF void wlx_set_style_transform(WLX_Context *ctx, WLX_Style_Transform_Fn fn, void *user);
```

Installs (or clears, with `NULL`) the context's style transform: the one
place an application reshapes text styles. The core applies it to the
`WLX_Text_Style` immediately before every text callback - draw, measure
and advances alike - and nowhere else, so widget options, the command
buffer and retained geometry hold nominal styles while the backend sees
only transformed ones, and draw, measure and advances always agree. The
function must be pure in `(style, user)` and return a style the backend
can render. Every call counts as a measurement-environment change:
retained text geometry measured under the previous transform is rebuilt
on the next frame. Change the transform's behaviour only through this
call; mutating `user` behind it leaves retained geometry stale.

Call it when the transform changes, not on every frame. Each call is an
environment change even when it installs the same function, and the frame
after it differs from the one before by definition, so a call before every
frame keeps a waiting loop from ever resting (see
[Frames on demand](LAYOUT_MODEL.md#frames-on-demand)).

```c
static WLX_Text_Style scale_for_raylib(WLX_Text_Style s, void *user) {
    (void)user;
    if (s.font_size > 0) s.font_size = (int)(s.font_size * 1.31f + 0.5f);
    return s;
}
wlx_set_style_transform(ctx, scale_for_raylib, NULL);
```

### Per-span colour (`WLX_Text_Span_Color_Fn`)

```c
typedef struct {
    const char *text;    // the document
    size_t length;       // its length
    size_t line;         // hard line index of the span, 0-based
    size_t line_start;   // the hard line's first byte
    size_t line_next;    // the next hard line's first byte, or length
    size_t offset;       // the span starts here
    size_t limit;        // the visible record's end; nothing past it draws this call
} WLX_Text_Span_Query;

typedef WLX_Color (*WLX_Text_Span_Color_Fn)(const WLX_Text_Span_Query *q,
                                            size_t *span_end, void *user);
```

The callback type behind `wlx_editor`'s `.span_color` / `.span_color_user`
(syntax highlighting) and `.span_back_color` / `.span_back_color_user`
(search hits). A text widget asks it at draw time, for the visible records
only: return the colour of the bytes from `q->offset` and set `*span_end`
past the span's last byte (greater than `q->offset`, at most `q->length`; it
arrives preset to `q->limit`). The next question about the record starts where
this answer ended. The core clips the end to `q->limit` and advances one text unit
when it does not progress (an assertion under `WLX_DEBUG`). A non-zero colour
takes the widget's disabled shift and effective opacity like its own colours.
Colours are asked every frame and never retained; the application owns the
tokenizer, or the list of hits, and its state. Edges are placed from the
retained advances, so geometry is unchanged and steady frames measure
nothing more.

- **As a text colour,** a zero colour means the widget's `front_color`. Each
  visible record is walked whole, from its first byte. An end
  inside a grapheme cluster snaps forward to the cluster's end, so no cluster
  draws in two colours and `q->offset` is always a cluster boundary. The
  context's style transform still applies afterwards, at the boundary. A
  kerning pair across a colour edge is lost in the drawn glyphs (zero on
  monospace fonts). On Raylib each piece starts on a whole device pixel, so with
  a font drawn at another size than its atlas, whose advances are fractional,
  the gap at an edge can be up to a pixel off.
- **As a background,** a zero or fully transparent colour paints nothing. A
  span that covers part of a cluster paints the whole cluster, and `q->offset`
  is where the last answer ended, which can be inside one. The text is not cut
  at a background's edge. Text out of view is not asked about, so a record's
  first `q->offset` can lie anywhere in it, in the middle of a hit too. Do not
  rely on the order in which the two callbacks run.

See `docs/EDITOR_MODEL.md` §11 and `docs/WIDGETS.md` "Per-span colour" and
"Per-span background".

### In-tree adapter capabilities

Which optional callbacks each shipped adapter wires (required callbacks
are implemented by all three; a `-` cell takes the core's software
fallback):

| Optional callback | Raylib | SDL3 | WASM |
|---|---|---|---|
| `draw_circle` / `draw_ring` | yes | yes | yes |
| `measure_text_advances` | yes | debug font, or SDL3_ttf built with font variants | yes |
| `draw_gradient_v` | yes | - (banded fallback) | - (banded fallback) |
| `draw_shadow` / `draw_glow` | - (layered fallback) | - (layered fallback) | - (layered fallback) |
| `clipboard_get` / `clipboard_set` | yes | yes | yes |
| `set_cursor` | yes | yes | yes (host CSS cursor) |
| `get_content_scale` | yes (`GetWindowScaleDPI().x`; off Apple only under `FLAG_WINDOW_HIGHDPI`, else 1.0) | yes (`SDL_GetWindowDisplayScale`) | yes (`devicePixelRatio`) |
| `set_text_input_area` | - (committed text only, no composition) | yes (`SDL_StartTextInputWithProperties`, `SDL_SetTextInputArea`, `SDL_EVENT_TEXT_EDITING`) | yes (a hidden text proxy at the caret; composition and dead keys through it) |

### `wlx_backend_is_ready`

```c
static inline bool wlx_backend_is_ready(const WLX_Context *ctx);
```

Returns `true` if `ctx` is non-NULL and all required backend function pointers
are set. It does not check `contract_version`; `wlx_begin` does, with a
release-live `WLX_HARD_ASSERT`, after these pointer checks and before any
callback runs. Both text callbacks, `draw_text` and `measure_text`, are
required. Optional callbacks such as
`draw_circle`, `draw_ring`, `draw_shadow`, `draw_glow`, `draw_gradient_v`,
and `measure_text_advances` are not required for readiness.

---

## Types — Enums

### `WLX_Orient`

```c
typedef enum {
    WLX_HORZ,   // Horizontal: children flow left-to-right
    WLX_VERT,   // Vertical: children flow top-to-bottom
} WLX_Orient;
```

### `WLX_Align`

```c
typedef enum {
    WLX_ALIGN_NONE,       // No alignment (use raw slot rect)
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
```

Used for both widget placement inside a slot (`slot_align`: the widget rect
inside its layout slot) and content placement inside a widget
(`content_align`: text or image inside the widget rect). The names pair with
`padding` (slot inset) and `content_padding` (content inset).

### `WLX_Size_Kind`

```c
typedef enum {
    WLX_SIZE_AUTO,      // Auto-size (equal division of remaining space)
    WLX_SIZE_PIXELS,    // Fixed pixel size
    WLX_SIZE_PERCENT,   // Percentage of parent dimension (0.0–1.0)
    WLX_SIZE_FLEX,      // Flex/weight — proportional share of remaining space
    WLX_SIZE_FILL,      // Viewport-fill: fraction of the innermost scroll panel viewport (or root rect)
    WLX_SIZE_CONTENT,   // Content-fit: size measured from the child's preferred height (one-frame delay)
} WLX_Size_Kind;
```

### `WLX_Slot_Size`

```c
typedef struct {
    WLX_Size_Kind kind;
    float value;       // Pixels, percentage (0–1), or flex weight
    float min;         // 0 = unconstrained
    float max;         // 0 = unconstrained
} WLX_Slot_Size;
```

Describes how a single slot in a layout or grid is sized.

### `WLX_Key_Code`

```c
typedef enum {
    WLX_KEY_NONE = 0,
    WLX_KEY_ESCAPE, WLX_KEY_ENTER, WLX_KEY_BACKSPACE, WLX_KEY_TAB, WLX_KEY_SPACE,
    WLX_KEY_LEFT, WLX_KEY_RIGHT, WLX_KEY_UP, WLX_KEY_DOWN,
    WLX_KEY_A .. WLX_KEY_Z,
    WLX_KEY_0 .. WLX_KEY_9,
    WLX_KEY_DELETE, WLX_KEY_HOME, WLX_KEY_END, WLX_KEY_PAGE_UP, WLX_KEY_PAGE_DOWN,
    WLX_KEY_F1 .. WLX_KEY_F12,
    WLX_KEY_INSERT,
    WLX_KEY_COUNT
} WLX_Key_Code;
```

Backend-neutral key codes. Backend adapters map platform keys to these values.
New codes are only ever appended before `WLX_KEY_COUNT` (existing values never
change); `WLX_KEY_COUNT` sizes the `keys_*` arrays in `WLX_Input_State`.
Printable glyphs arrive through `text_input`, not as key codes.

### `WLX_Key_Mod`

```c
typedef enum {
    WLX_MOD_SHIFT = 1 << 0,
    WLX_MOD_CTRL  = 1 << 1,
    WLX_MOD_ALT   = 1 << 2,
    WLX_MOD_SUPER = 1 << 3,
} WLX_Key_Mod;
```

Modifier-key state as an orthogonal bitfield (modifiers qualify other keys,
they are not `WLX_Key_Code` entries). Backends refresh
`WLX_Input_State.modifiers` each frame; query with `wlx_mod_down()`. Editing
shortcuts use `wlx_mod_command_down()`, which resolves to `WLX_MOD_SUPER`
(Cmd) on Apple platforms, in a browser there as well, and to `WLX_MOD_CTRL`
with `WLX_MOD_ALT` up elsewhere.

### `WLX_Layout_Kind`

```c
typedef enum {
    WLX_LAYOUT_LINEAR,  // wlx_layout_begin / wlx_layout_begin_auto
    WLX_LAYOUT_GRID,    // wlx_grid_begin / wlx_grid_begin_auto
} WLX_Layout_Kind;
```

### `WLX_Layout_Owner`

```c
typedef enum {
    WLX_OWNER_LAYOUT = 0,     // closed by wlx_layout_end (every begin and constructor)
    WLX_OWNER_OVERLAY,        // an overlay root: closed by wlx_overlay_end
    WLX_OWNER_SCROLL_PANEL,   // a scroll panel's content wrapper: closed by wlx_scroll_panel_end
} WLX_Layout_Owner;
```

`WLX_Layout.owner` records which end closes a layout record. The ends check
it: an end of the wrong kind is a contract error, reported once and repaired
by closing each container with its own end (see
[Error Reporting](#error-reporting)).

### `WLX_Image_Scale`

```c
typedef enum {
    WLX_IMAGE_SCALE_STRETCH = 0,
    WLX_IMAGE_SCALE_FIT,
    WLX_IMAGE_SCALE_FILL,
    WLX_IMAGE_SCALE_NONE,
} WLX_Image_Scale;
```

How a texture is fitted into a target rect. Used by `wlx_image` and the
image-capable `wlx_button` / `wlx_label`. `STRETCH` distorts the image to the
target; `FIT` preserves aspect with letterbox/pillarbox; `FILL` preserves
aspect by cropping the source; `NONE` renders 1:1 pixels anchored by the
alignment.

### `WLX_Image_Placement`

```c
typedef enum {
    WLX_IMAGE_PLACEMENT_LEFT = 0,
    WLX_IMAGE_PLACEMENT_RIGHT,
    WLX_IMAGE_PLACEMENT_TOP,
    WLX_IMAGE_PLACEMENT_BOTTOM,
} WLX_Image_Placement;
```

Where an image sits relative to text inside an image-capable widget. Used by
image+text `wlx_button` and image+text `wlx_label`.

---

## Types — Input

### `WLX_Input_State`

```c
#define WLX_INPUT_TEXT_BYTES    128   // text_input capacity, NUL included (fixed)
#define WLX_INPUT_PREEDIT_BYTES 128   // preedit capacity, NUL included (fixed)

typedef struct {
    // Mouse
    int   mouse_x, mouse_y;
    bool  mouse_down;        // Left button is down this frame
    bool  mouse_clicked;     // True for one frame on left press
    bool  mouse_right_down;
    bool  mouse_right_clicked;   // True for one frame on right press
    bool  mouse_middle_down;
    bool  mouse_middle_clicked;  // True for one frame on middle press
    // Platform
    bool  command_is_super;  // The command key is Cmd; ask wlx_command_is_super()
    bool  keyboard_away;     // The keyboard is elsewhere: no widget holds the keyboard focus
    // Wheel
    float wheel_delta;       // Vertical wheel detents (positive = up)
    float wheel_delta_x;     // Horizontal wheel detents (same polarity family)
    // Keys
    bool  keys_down[WLX_KEY_COUNT];     // Current held-down states
    bool  keys_pressed[WLX_KEY_COUNT];  // True for one frame on press
    bool  keys_repeated[WLX_KEY_COUNT]; // True on each OS auto-repeat tick
    uint32_t modifiers;                // Active WLX_Key_Mod bits this frame
    // Committed text
    char  text_input[WLX_INPUT_TEXT_BYTES]; // Committed text this frame (a stream)
    // Composition
    char    preedit[WLX_INPUT_PREEDIT_BYTES]; // The composition string (state, not a stream)
    int32_t preedit_cursor;      // Caret inside it, in codepoints; -1 unknown
    int32_t preedit_sel_len;     // Selected clause after the caret, in codepoints; -1 unknown
} WLX_Input_State;
```

Populated by the backend's input handler each frame. Access via `ctx->input`.
The fields are grouped mouse, wheel, keys, committed text, composition. The
web host writes them at fixed byte offsets, which `wollix_wasm.h` asserts,
so the struct, the asserts and the host's table change together.

`command_is_super` is for a backend that learns the platform only at run time.
The web host sets it. A backend that is compiled for its platform leaves it
`false`, also on a Mac, where the build itself knows the answer.

`keyboard_away` is held state: true for as long as the platform knows the
application does not have the keyboard, because another control of a page
it shares has it. On every frame that starts with it set:
- no widget holds the keyboard focus: the focus ring is dropped, and a
  field or editor being typed in lets go (it reports `just_unfocused`
  once), as a press elsewhere would make it;
- a widget's request for the focus waits until the keyboard comes back;
- a press held on a widget, such as a drag, goes on.

A change of it is a changed frame. `false`, as a zeroed struct has it, means
the application has the keyboard, so a backend that never knows leaves it
alone; the native backends do.

`keys_repeated` fires on the platform's auto-repeat ticks (in addition to the
one-shot `keys_pressed` on the initial press); widgets that should react to a
held key use `wlx_is_key_actuated()` (= pressed or repeated).
A backend does not report a key the platform's input method consumed, one
that confirms, edits or cancels a composition: it belongs to the
composition, not to the widget. The web host drops a keydown with
`isComposing` set or keyCode 229; SDL3 delivers none for such keys. The
core does not rely on it: a frame that begins with a composition in a
text widget is the input method's, so a key reported in it (also on the
frame the composition commits or is cancelled) neither edits the widget
nor blurs it, and Tab does not traverse; keys act again from the next
frame.

**Presses and their modifiers.** A frame's `modifiers` are the ones its
key presses were made with, all of them; a frame with no press carries
the modifiers held. So Ctrl+F pressed and released between two frames
reads as Ctrl+F, and F followed at once by Ctrl reads as F. A backend
keeps this by ending a frame's presses at a modifier change, between two
presses or after a press no frame has read yet; the rest go to the next
frame, which follows at once, and the text typed after them goes with
them, so a frame never applies text typed after a key it does not report.
A key pressed and let go within the frame's
presses is reported pressed and not down (`keys_pressed` without
`keys_down`), so a quick tap is never lost. Auto-repeat ticks carry the
held modifiers.

**Presses in the order they were made.** The core applies a frame's text
before Backspace, Delete, the arrows, Home and End, applies the command
chords (select-all, cut, copy, paste, undo) before the text, and walks the
Tab ring at the frame's start. So a frame carries either a run of presses
that type text, with their text, or one press that types no text, with no
text at all, and no key twice; a backend ends the frame's presses before
and after a press that types no text, and at a key already among them. A
press types text when its key is a letter, a digit or Space and the
modifiers hold neither Ctrl nor Super. Text that comes with no press (a
key with no `WLX_Key_Code`, such as the comma, or an input method's
commit) never shares a frame with a press that types no text: the text
typed before such a press has a frame before it, and the text typed after
it the frame after it. So Backspace followed at once by x, or by a comma,
deletes, then types, as it does a key per frame, and three quick
Backspaces delete three characters. Presses that type text share a frame:
their order is the text's.

The three adapters keep it with one key queue they share: each hands it
its presses, with their modifiers, and its text in the order they came, and
each frame takes the next batch from it.

- **The web host** takes presses from its key events, each with the event's
  modifiers, and text from its key events, its text proxy and the end of a
  composition; it runs the frames of the presses waiting inside a key event
  that needs their result (the clipboard's copy and cut, a shared page's
  Tab).
- **SDL3** takes presses from its key events, each with the event's
  modifiers, and text from its text events.
- **Raylib** takes presses from its key queue, which holds no modifiers and
  no releases, and text from a character queue that does not interleave
  with it: see [`wlx_process_raylib_input`](#wlx_process_raylib_input) for
  what it can tell.

A custom backend that reads the modifiers per frame keeps working as
before; to follow the rule, it reads each press with the modifiers of its
own event, ends a frame's presses at a modifier change, at a press that
types no text and at a key already among them, holds back the text typed
after a press it holds back, and gives a frame with a press that types no
text no text: the text before that press goes in a frame of its own.

**Wheel contract.** Both wheel fields carry *unquantized float detents*:
`1.0` is one notch of a clicky mouse wheel, and precision trackpads report
fractions. Backends pass the platform value through without quantizing,
debouncing, or clamping. `wheel_delta` is positive when scrolling up;
`wheel_delta_x` uses the same sign family (positive moves a horizontal offset
back toward zero), so consumers apply `offset -= delta * speed` on either
axis. Scroll panels consume the vertical axis; the editor consumes both.

**Buttons.** The unprefixed `mouse_*` fields are the left button. Right and
middle carry a down state and a one-frame press edge; they have no drag
semantics and never affect focus or the left-press ownership. Query any
button with `wlx_is_mouse_down()` / `wlx_is_mouse_pressed()`, or read
`right_clicked` on a `WLX_Interaction` for the topmost-wins widget
resolution.

**Text channels.** `text_input` is a *stream*: the backend accumulates the
frame's committed text into it (NUL terminated, whole UTF-8 sequences
only, a codepoint that does not fit is dropped with the rest of the burst
and never split at the cap, so a later event of the same frame does not
land after the gap) and the core drains it once per frame. An adapter
appends each event with `wlx_utf8_append_whole(dst, cap, len, src,
src_len)`, which returns the new length; one short of `len + src_len`
means the burst is over.
`preedit` is *state*: the whole composition string the platform's input
method currently shows, as of the end of the frame's event pump, replaced
by each update and empty when no composition is in flight, under the same
NUL and whole-codepoint rules. `preedit_cursor` is the caret inside the
composition and `preedit_sel_len` the length of the selected clause after
it, both in codepoints from the start of `preedit`, `-1` when the platform
gives none; the core maps them to bytes, snaps the caret forward to a
grapheme-cluster boundary of the string and clamps to the string's end. Committed text
keeps arriving through `text_input`, including the commit that ends a
composition. A backend empties `preedit` when its window loses focus:
the input method ends or abandons the composition there and an unfocused
window is told nothing, so a string left in place would outlive it (the
SDL3 adapter does this on `SDL_EVENT_WINDOW_FOCUS_LOST`, the web host on
its proxy's `blur`). The two capacities are the fixed constants
`WLX_INPUT_TEXT_BYTES` and `WLX_INPUT_PREEDIT_BYTES` (128, not
overridable: the WASM host asserts the layout at build time). See
[Composition input](WIDGETS.md#composition-input) for what the widgets
do with the string.

**Layout.** The fields are grouped mouse, wheel, keys, committed text,
composition (input state v3). A host that writes the struct directly (the
WASM host) writes at fixed byte offsets, and `wollix_wasm.h` static-asserts
them, so a field added to a group moves the offsets after it: the struct,
the asserts and the host's table change in one commit. v3 removed
`mouse_held`, the legacy twin of `mouse_down`.

### `WLX_Input_Handler`

```c
typedef void (*WLX_Input_Handler)(WLX_Context *ctx);
```

Callback passed to `wlx_begin()`. Called once per frame to fill `ctx->input`.

---

## Types — Interaction

### `WLX_Interact_Flags`

```c
typedef enum {
    WLX_INTERACT_HOVER    = 1 << 0,  // Hover detection (sets hot_id)
    WLX_INTERACT_CLICK    = 1 << 1,  // Button-like: press + release while hovering = clicked
    WLX_INTERACT_FOCUS    = 1 << 2,  // Input-like: stays focused until click elsewhere, Escape, or Enter (unless FOCUS_HOLD_ENTER)
    WLX_INTERACT_DRAG     = 1 << 3,  // Slider-like: active while mouse held after click
    WLX_INTERACT_KEYBOARD = 1 << 4,  // Space/Enter while keyboard-focused, or hot and no focus ring shows, triggers clicked (not with Ctrl, Alt or Super held); with CLICK or DRAG, a Tab stop
    WLX_INTERACT_FOCUS_HOLD_ENTER = 1 << 5,  // Modifies FOCUS: Enter does not blur (multiline input); inert without FOCUS
    WLX_INTERACT_TEXT_CURSOR = 1 << 6,  // Show the I-beam while this rect owns the pointer
    WLX_INTERACT_FOCUS_HOLD_TAB = 1 << 7,  // Modifies FOCUS: while focused, Tab stays with the widget (editor indent)
    WLX_INTERACT_TAB_SKIP = 1 << 8,  // Never a Tab stop: for what only the mouse operates. It still takes the pointer from what is behind it
    WLX_INTERACT_TAKE_FOCUS = 1 << 9,  // Ask for the keyboard focus, once each time the flag turns on
    WLX_INTERACT_HOLD_LEFT_RIGHT = 1 << 10,  // Left and Right stay with the focused widget in an .arrow_nav container (slider, stepper)
} WLX_Interact_Flags;
```

Combine with bitwise OR. Use only **one** of `CLICK` / `FOCUS` / `DRAG` per
call. The Enter press that blurs a `FOCUS` widget is consumed for the rest of
that frame: it cannot also keyboard-activate a later `KEYBOARD` widget.
`TEXT_CURSOR` is orthogonal to the rest: it only tags the recorded rect with
the I-beam shape for the backend's `set_cursor` (the inputbox and editor set
it; a custom text-like widget can too).

**Keyboard focus (Tab) stops.** A query is a Tab stop when it is
`FOCUS`-class, `CLICK | KEYBOARD` or `DRAG | KEYBOARD` (the slider), and
not `TAB_SKIP`. `KEYBOARD`
activation fires on Space/Enter for **one widget**: the one with the focus
ring, or the hovered one while no ring shows. A Tab-focused button clicks
without the pointer near it, and the button the pointer rests on does not.
Pressed with Ctrl, Alt or Super, the two keys activate nothing and Enter blurs no
`FOCUS` widget: the press is the application's, which reads it with
`wlx_is_key_pressed` and `wlx_mod_down`. Shift makes no difference.
`FOCUS_HOLD_TAB` makes a focused widget keep Tab for itself (the editor
inserts `\t`); the user leaves it with Escape, then Tab. A Tab-focused
`FOCUS` widget also acquires typing focus (`focused = true`), exactly as a
click would. A query whose rect is scrolled out of view is a stop too if the
scroll panels around it can bring it into view (`.follow_focus`), and they do when
the focus arrives: a custom widget in a panel needs nothing for it. One that a
`.clip` layout crops away is none.

**Arrow keys.** In a container with `.arrow_nav` the arrows move the focus from one
Tab stop to another, a custom widget's included. A widget that uses Left and Right
itself, as a slider does, adds `HOLD_LEFT_RIGHT`: they then stay with it while it has
the ring, and it reads them with `wlx_is_key_actuated`. A `FOCUS` widget keeps them
without the flag while it takes typing, and with `FOCUS_HOLD_ENTER` all four.

**Taking the focus from code.** `TAKE_FOCUS` asks for the keyboard focus. It
moves to the widget at the start of the next frame, and the request asks for
that frame. Only a query that can hold the focus can ask: the kinds listed
above, in view or not. Anywhere else the flag does nothing, and a `WLX_DEBUG`
build warns once. A flag left on is one request; it asks again after it was off,
or after the widget was disabled or not drawn, for a frame. When and to whom the
focus moves is described in
[Layout model - Focus from code](LAYOUT_MODEL.md#focus-from-code). The built-in
widgets ask through their `.take_focus` option.

### `WLX_Cursor_Shape`

```c
typedef enum {
    WLX_CURSOR_ARROW = 0,
    WLX_CURSOR_IBEAM,
    WLX_CURSOR_COUNT
} WLX_Cursor_Shape;
```

Mouse cursor shape the core asks the backend to show through the optional
`set_cursor` callback. `ARROW` is `0` so a zero-initialized context matches
every platform's default cursor; the enum is append-only.

### `WLX_Text_Input_Area`

```c
typedef struct {
    bool     active;     // an editable text widget holds focus this frame
    WLX_Rect line;       // the caret's visual line, kept inside the widget's text band (units;
                         // a caret outside the band pins to the nearer edge)
    float    cursor;     // caret x offset from line.x (units)
    bool     multiline;  // textarea / editor
    bool     password;   // masked field
} WLX_Text_Input_Area;
```

Where the platform's input method should anchor itself: the caret line
of the editable text widget that holds focus this frame, assembled by the
core from the widget's caret geometry and pushed through the optional
`WLX_Backend.set_text_input_area` callback from `wlx_end`, only when it
changed. `active` is focus: it does not follow the caret's blink or
whether the caret line is in view. With `active` false the other members
are zero. `multiline` and
`password` let a platform pick its keyboard and prediction behaviour
(SDL3 takes them as start-time properties, so the adapter restarts text
input when they change). Read the last pushed value with
`wlx_text_input_area`.

### `WLX_Input_Claims`

```c
typedef struct {
    bool tab;          // the next Tab stays inside
    bool shift_tab;    // the next Shift+Tab stays inside
    bool wheel_up;     // a positive wheel_delta would move a scrollable under the pointer
    bool wheel_down;   // a negative wheel_delta would
    bool wheel_left;   // a positive wheel_delta_x would
    bool wheel_right;  // a negative wheel_delta_x would
} WLX_Input_Claims;
```

What the next frame would do with the inputs a page shared with other
content splits between the application and the page around it. True means
the frame would use the input. Pushed through the optional
`WLX_Backend.set_input_claims` callback from `wlx_end`, only when it changed
(see **Input claims** under [`WLX_Backend`](#wlx_backend)). Up and left mean
toward offset 0. The wheel flags are read with the modifiers of the frame,
so an editor that turns a Shift wheel sideways claims it by its horizontal
room.

### `WLX_Interaction`

```c
typedef struct {
    WLX_Id id;
    bool hover;           // Mouse is over widget
    bool pressed;         // Mouse is currently down on this widget
    bool clicked;         // Click completed (CLICK mode) or keyboard activated
    bool right_clicked;   // Right press landed here this frame (press-frame edge)
    bool focused;         // Has focus (FOCUS mode)
    bool active;          // Being pressed, dragged, or focused
    bool just_focused;    // Became focused this frame
    bool just_unfocused;  // Lost focus this frame
    bool disabled;        // The widget was queried as disabled
    bool by_key;          // clicked came from Enter or Space, not from the mouse
} WLX_Interaction;
```

Returned by `wlx_get_interaction()`. A built-in widget with `.disabled`
set is queried through an internal disabled-aware variant: `hover` may
still be set (so disabled controls can anchor tooltips) but `pressed`,
`clicked`, `right_clicked`, `focused`, `active`, `just_focused`, and
`just_unfocused` are forced to `false`. `disabled` mirrors the resolved
gate so widget bodies can branch on it without re-reading the option
surface. See [WIDGETS.md § Disabled
state](WIDGETS.md#disabled-state) for the coverage matrix and effect.

`right_clicked` is resolved for every enabled query regardless of the flag
set: the previous frame's topmost candidate under the pointer owns a fresh
right press (so popup content wins over the base widget it covers), and the
edge fires on the press frame, not on release. A right press never blurs a
focused widget and never disturbs a left press or drag in progress.

`by_key` says how a `clicked` came about, for a widget to which the place of
a click matters: a stepper that goes down on its left half and up on its
right half goes up on Enter. When the mouse completes a click on the widget
in the frame of the key press, the click is the mouse's. It is never true
without `clicked`.

---

## Types — Layout

### `WLX_Layout`

```c
typedef struct {
    WLX_Layout_Kind kind;
    WLX_Rect rect;
    size_t count;
    size_t index;
    float accumulated_content_height;

    union {
        WLX_Layout_Linear linear;   // the linear layout's fields
        WLX_Layout_Grid   grid;     // the grid's fields
    };
} WLX_Layout;
```

Internal layout node pushed onto the layout stack. Typically not accessed
directly — use the layout API functions instead.

### `WLX_Widget_Opt`

```c
typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    WLX_WIDGET_SIZING_FIELDS;
    WLX_Color back_color;
    WLX_BORDER_FIELDS;
    const char *id;
    bool from_defaults;
} WLX_Widget_Opt;
```

Option struct for the `wlx_widget()` colored-rectangle macro. Follows the same
designated-initializer pattern as all other widget option structs.

---

## Types — Persistent State

### `WLX_Id`

```c
typedef uint64_t WLX_Id;
```

The widget id type: the key of every interaction and persistent-state
lookup, 64-bit on every target including wasm32. `0` is reserved for "no
widget". Ids derive from the call site and the ID stack (see the Identity
Model below), so they are not stable across builds; print one with
`PRIu64`. Passing a `size_t` where a `WLX_Id` is expected compiles
unchanged. A `size_t` that stores an id also compiles silently, but on wasm32
it keeps 32 of the 64 bits and never compares equal again: declare it
`WLX_Id`.

### `WLX_State`

```c
typedef struct {
    WLX_Id id;
    void  *data;
} WLX_State;
```

Handle returned by `wlx_get_state()`. The `data` pointer is zero-initialized on
first access. Its lifetime:

- `data` is valid through the frame that returned it.
- The state survives across frames while its id is requested at least once
  every `WLX_STATE_MIN_AGE` frames (300).
- State that goes unrequested longer than that may be reclaimed at a
  `wlx_begin` once the context holds more than `WLX_STATE_EVICT_THRESHOLD`
  entries (4096), or at any time by `wlx_state_prune`. Below the threshold,
  and without a prune call, nothing is ever reclaimed.
- Reclaimed state comes back zeroed on its next request, exactly as a first
  request.
- Reclamation drops the block without notice, so state must not own
  resources: no heap pointers, handles or anything else that needs
  releasing. An application whose state must own resources, or must
  outlive long absences, defines `WLX_STATE_EVICT_THRESHOLD` as `0`.

Ages count frames, not seconds. Both macros, and `WLX_STATE_RECYCLE` (`1`;
`0` under an address sanitizer, so a use after reclamation is reported
rather than served from a recycled block), are `#ifndef`-overridable before
the include.

### `WLX_State_Map`

```c
typedef struct {
    WLX_State_Map_Slot *slots;
    size_t count, capacity;
} WLX_State_Map;
```

Open-addressing hash map of all persistent state entries. Stored in
`ctx->states`.

### `WLX_Allocator`

```c
typedef struct WLX_Allocator {
    void *(*alloc)(size_t size, void *user);
    void *(*realloc)(void *ptr, size_t old_size, size_t new_size, void *user);
    void  (*free)(void *ptr, size_t size, void *user);
    void *user;
} WLX_Allocator;
```

Optional runtime allocator interface for arena-backed frame buffers. When an
arena does not have an attached allocator, Wollix continues to use the compile-
time `wlx_alloc` / `wlx_realloc` / `wlx_free` override path.

### `WLX_Sub_Arena`

```c
typedef struct {
    void *items;
    size_t count;
    size_t capacity;
    size_t item_size;
    size_t high_water;
    size_t grows;           // times the buffer grew since init (one per reallocation)
    WLX_Allocator *allocator;
} WLX_Sub_Arena;
```

The growable buffer behind each of the context's frame arenas (see
`WLX_Arena_Pool` below). It is internal and may change in any release:
the type sits in the header's internal section because `WLX_Context`
embeds it, and its helpers are defined in the implementation, where only
the library and its companion headers call them.

Internal helper operations:
- `wlx_sub_arena_init`
- `wlx_sub_arena_reserve`
- `wlx_sub_arena_alloc`
- `wlx_sub_arena_alloc_bytes`
- `wlx_sub_arena_reset`
- `wlx_sub_arena_destroy`
- `wlx_sub_arena_at`
- `wlx_sub_arena_bytes_at`

### `WLX_Arena_Pool` and `WLX_Arena_Pool_Config`

```c
typedef struct {
    WLX_Allocator *contiguous;  // backs flat float offset arrays
    WLX_Allocator *general;     // backs scratch, commands, layouts, stacks
} WLX_Arena_Pool_Config;
```

`WLX_Arena_Pool` owns every per-frame buffer on `WLX_Context` (slot offsets,
scratch, commands, cmd_ranges, layouts, scroll panel stack, id stack, opacity
stack). Buffers are grouped into a `contiguous` group (must remain a flat
array, currently slot offsets) and a `general` group (everything else). When
either group's allocator is `NULL`, the underlying sub-arenas use the
compile-time `wlx_realloc` / `wlx_free` macros, preserving zero behavior
change on desktop.

Pool operations are internal; callers configure the pool via
`wlx_context_set_allocators`.

### `wlx_context_set_allocators`

```c
void wlx_context_set_allocators(WLX_Context *ctx, const WLX_Arena_Pool_Config *cfg);
```

A context starts zeroed (`WLX_Context ctx = {0};`, or `memset`); the
adapter's init then attaches the backend, and `wlx_begin` initialises the
arena pool with the default allocators on the first frame. To attach a
runtime allocator to either arena group, call this before the first frame.
It does not zero the context, so it works before or after the adapter's
init. A `NULL` config, or a `NULL` member, takes the `wlx_realloc` /
`wlx_free` macros. Called after the first frame, once the arenas hold
memory, it is reported (`WLX_ERR_BAD_ARGUMENT`) and ignored: a change would
strand that memory.

### WASM page-pool: `WLX_Wasm_Pool` and `wlx_wasm_allocator`

Defined in `wollix_wasm.h`.

```c
typedef struct {
    WLX_Wasm_Block *free_list[WLX_WASM_POOL_CLASSES];
    size_t alloc_count;
    size_t reuse_count;
    size_t free_count;
    size_t bytes_in_use;
    size_t high_water;
} WLX_Wasm_Pool;

WLX_Allocator wlx_wasm_allocator(WLX_Wasm_Pool *pool);
```

Power-of-two free-list allocator targeted at the bare-WASM backend, where
the libc shim's `free` is a no-op and every `realloc` would otherwise leak
the old block. Buckets cover sizes from 256 bytes
(`WLX_WASM_POOL_MIN_ORDER`, default 8) up to 1 MiB
(`WLX_WASM_POOL_MAX_ORDER`, default 20); both orders are compile-time knobs,
overridable before including `wollix_wasm.h`. Typical usage attaches the
allocator to
the `general` group of `WLX_Arena_Pool_Config`:

```c
static WLX_Wasm_Pool g_pool;
static WLX_Allocator g_alloc;

g_alloc = wlx_wasm_allocator(&g_pool);
WLX_Arena_Pool_Config cfg = { .contiguous = NULL, .general = &g_alloc };
wlx_context_set_allocators(ctx, &cfg);
wlx_context_init_wasm(ctx);
```

The counters on `WLX_Wasm_Pool` provide the validation hook: in steady
state `alloc_count` stops growing while `reuse_count` continues to climb.

---

## Types — Theme

### `WLX_Theme`

```c
typedef struct {
    // Global colors
    WLX_Color background;        // Window / panel clear color
    WLX_Color foreground;        // Default text color
    WLX_Color surface;           // Widget background
    WLX_Color border;            // Default border color
    float     border_width;      // Default border width (0 = no border)
    WLX_Color accent;            // Active / focused accent

    // Text
    WLX_Font font;               // Default font (0 = backend default)
    int      font_size;          // Default font size

    // Geometry
    float   padding;             // Default inner padding
    float   roundness;           // Default corner roundness (0 = sharp)
    int     rounded_segments;    // Segment count for rounded drawing
    int     min_rounded_segments; // Minimum segment floor for fully-round widgets (0 = no minimum)

    // Interaction
    float   hover_brightness;    // Brightness shift on hover

    // Disabled state (see WIDGETS.md § Disabled state)
    float   disabled_brightness; // WLX_UNSET → skip; otherwise applied via wlx_color_brightness
    float   disabled_opacity;    // <0 → skip multiply; built-in presets use 0.55f

    // Opacity
    float   opacity;             // Global opacity multiplier (<0 = unset sentinel, 0.0–1.0 = explicit)

    // Widget-specific overrides: each comment names what a zero value (for
    // a border width, a negative one) falls back to
    struct {
        WLX_Color border_focus;  // {0} → accent
        WLX_Color cursor;        // {0} → foreground
        WLX_Color selection;     // {0} → accent at alpha 90
        float     border_width;  // < 0 → global border_width; 0 → no border
    } input;

    struct {
        WLX_Color track;         // {0} → midway between surface and border
        WLX_Color thumb;         // {0} → foreground
        WLX_Color label;         // {0} → foreground
        float    track_height;   // <= 0 → 6
        float    thumb_width;    // <= 0 → 14
    } slider;

    struct {
        WLX_Color check;         // {0} → foreground
        WLX_Color border;        // {0} → border
        float     border_width;  // < 0 → global border_width; 0 → no border
    } checkbox;

    struct {
        WLX_Color track;              // {0} → slider.track (and its fallback)
        WLX_Color track_active;       // {0} → accent
        WLX_Color thumb;              // {0} → foreground
        float     track_to_height_ratio; // <= 0 → 2.0
        float     thumb_inset_ratio;  // <= 0 → 0.15
    } toggle;

    struct {
        WLX_Color ring;               // {0} → border
        WLX_Color fill;               // {0} → accent
        WLX_Color label;              // {0} → foreground
        float     border_width;       // < 0 → global border_width; 0 → no border
        float     selected_inset_ratio; // <= 0 → 0.25
    } radio;

    struct {
        WLX_Color track;         // {0} → slider.track (and its fallback)
        WLX_Color fill;          // {0} → accent
        float     track_height;  // <= 0 → slider.track_height (and its fallback)
        float     segment_gap;   // gap between segmented cells; <= 0 → 2 px
    } progress;

    struct {
        WLX_Color bar;           // Scrollbar thumb color
        float    width;          // Scrollbar width (<= 0 → 10)
    } scrollbar;

    struct {
        float blur;   // 0 → 8 px fallback
        int   layers; // 0 → 4 fallback
    } shadow;

    struct {
        float spread; // 0 → 4 px fallback
        int   rings;  // 0 → 3 fallback
    } glow;
} WLX_Theme;
```

Every per-widget override has a fallback, so a theme written from the
global block alone still draws every widget: a zero colour or a size `<= 0`
takes the value its comment names, read through at every use (a theme
swapped mid-frame takes effect at once). Set `ctx->theme` before
`wlx_begin()`.

The `shadow` / `glow` sub-structs hold the default numeric knobs for the
first-class glow/shadow effect fields (see
[WIDGETS.md § Glow and shadow fields](WIDGETS.md)). A `0` knob resolves to the
hard fallback shown above; the built-in presets leave them zero.

---

## Types — Context

### `WLX_Context`

```c
typedef struct {
    WLX_Rect        rect;
    WLX_Backend     backend;
    WLX_Input_State input;

    struct {
        // Three widget identities, each independent of the others:
        WLX_Id hot_id;          // hover owner this frame (pointer-derived, re-arbitrated every frame)
        WLX_Id active_id;       // pressed / dragged / typing-focused widget (persists until released)
        WLX_Id focus_id;        // keyboard (Tab) focus ring; 0 = none
        bool   active_id_seen;  // active_id holder was queried this frame (else released at wlx_end)
        bool   focus_id_seen;   // focus_id holder was queried this frame (else released at wlx_end)
        bool   enter_consumed;  // an Enter already blurred a field this frame: no keyboard activation
        // Frame-begin ownership arbitration over the previous frame's
        // candidates (see LAYOUT_MODEL.md "Ownership Arbitration", also for
        // which one is topmost):
        bool   arbitrate;          // previous frame recorded candidates (false on a context's first frame)
        WLX_Id press_owner;        // topmost candidate under a fresh left press, latched until release
        WLX_Id right_press_owner;  // same for the right button; never touches focus or hot
        int    pointer_layer;      // layer of the pointer's topmost candidate (wheel routing)
        WLX_Id pointer_owner;      // that candidate, whichever widget is active (wheel routing)
        bool   active_is_focus;    // active_id holder is a typing-focus widget (inputbox/editor)
        bool   active_consumes_tab;// ... and holds Tab for itself (editor): Tab inserts, no traversal
        WLX_Id focus_released_id;  // typing focus released at frame begin; it still reports just_unfocused
        WLX_Id focus_gained_id;    // one-shot: Tab traversal or a request landed here; the widget acquires typing focus on its query
        WLX_Id focus_last_id;      // the widget the ring was on last, or that was clicked last (the first arrow in an .arrow_nav container)
        WLX_Id focus_look_id;      // the focus moved here this frame: its scroll panels look once more in the next
        WLX_Id focus_request_id;   // the widget that asked for the focus and has not got it yet (WLX_INTERACT_TAKE_FOCUS)
        bool   tab_consumed;       // one-shot: traversal, a press or a request used this frame's Tab; text edit must not insert it
        WLX_Rect focus_rect;       // clipped rect of the focus_id holder (focus ring geometry)
        bool   press_claimed;      // the press owner's own query ran (popups detect outside presses)
    } interaction;

    WLX_Arena_Pool  arena;     // Per-frame buffer pool (layouts, commands, stacks, ...)

    WLX_State_Map   states;    // Persistent per-widget state map

    WLX_Error_Fn error_handler;  // contract-error handler; set through wlx_set_error_handler
    void        *error_user;
    size_t       error_count;    // read through wlx_error_count

    const WLX_Theme *theme;    // NULL → &wlx_theme_dark
} WLX_Context;
```

Central state for the entire UI. Zero-initialize and set the backend before
use. Call `wlx_context_destroy()` when done to free internal buffers.

The interaction block is internal state shown for orientation; read it
through the public surface (`WLX_Interaction` results, `wlx_focused_id()`).
The three identities are worth keeping apart: **hot** is where the pointer
is, **active** is what the pointer (or typing focus) has hold of, **focus**
is where the keyboard ring sits. A Tab-focused inputbox is both focused and
active (it types); a Tab-focused button is focused only and activates on
Enter/Space; a hovered button is hot only.

Stack allocation is the standard pattern:

```c
WLX_Context ctx = {0};
wlx_context_init_raylib(&ctx);         // or wlx_context_init_sdl3(&ctx, win, ren)
ctx.theme = &wlx_theme_light;          // optional; NULL defaults to wlx_theme_dark
// ... use &ctx ...
wlx_context_destroy(&ctx);             // frees internal buffers
```

---

## Error Reporting

A caller-contract violation (more children than slots, a grid cell outside
the grid, an end without a begin or of the wrong kind, a widget with no layout
open, a count of zero, a required pointer that is NULL) is reported in
**every build**, and
the call then degrades the way its entry documents. Nothing here compiles
out under `NDEBUG`. Library invariants stay plain `assert()`s; memory guards
stay `WLX_HARD_ASSERT` (release-live and fatal, printing through
[`WLX_ERROR_PRINT`](#wlx_error_print) first).

### `WLX_Error_Code`, `WLX_Error`, `WLX_Error_Fn`

```c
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

typedef struct WLX_Error {
    WLX_Error_Code code;
    const char *message;      // static, human readable
    const char *file;         // caller site when the entry records one, else NULL
    int         line;
    const char *layout_file;  // begin site of the innermost open layout, else NULL
    int         layout_line;
} WLX_Error;

typedef void (*WLX_Error_Fn)(const WLX_Error *err, void *user);
```

`file`/`line` name the widget or begin call when the entry receives a call
site (every widget macro, every begin form, the slot-style entries and the
list clipper do); `layout_file`/
`layout_line` name the begin of the innermost layout open at the time,
which for an overrun is the layout that ran out and for a missing end is
the layout left open. The enum's names are stable; its numbering is not
promised across releases in 0.9.

### `wlx_set_error_handler`

```c
void wlx_set_error_handler(WLX_Context *ctx, WLX_Error_Fn fn, void *user);
```

Install the handler; `NULL` restores the default. **Handler contract:** it
runs on the calling thread inside the misusing call, before the
degradation; it sees every occurrence (at frame rate while a misuse
recurs); it may `abort` or `exit`; it must not call any `wlx_` function on
the same context (a `WLX_DEBUG` build asserts when a handler causes a
second report on that context); it must not `longjmp` past the frame,
because the layout stack and the command ranges would be left open.

### `wlx_error_count`

```c
size_t wlx_error_count(const WLX_Context *ctx);
```

Reports since the context was zeroed, in every build, with or without a
handler, never throttled. Cheap to show in a status bar.

### `wlx_set_debug_warn_handler`

```c
typedef void (*WLX_Debug_Warn_Fn)(const char *file, int line, const char *msg, void *user);
void wlx_set_debug_warn_handler(WLX_Context *ctx, WLX_Debug_Warn_Fn fn, void *user);
```

Install the receiver of a `WLX_DEBUG` build's warnings; `NULL` restores the
default. The warnings are heuristics, not contract errors: a widget hit
twice without an id push, a widget clipped by its slot, an option struct
not built from its defaults. `file`/`line` name the site, or are
`NULL`/`0` for a message with no site; `msg` is valid only during the
call.

- **When to call.** Any time after the context is zeroed or initialised,
  before the first frame included.
- **Without a handler.** Each warning prints as one line through
  [`WLX_ERROR_PRINT`](#wlx_error_print), the sink contract errors use, so
  it also reaches the console on bare WASM.
- **Once per site.** Most warnings go out once per site. After
  `WLX_DBG_WARN_SITES_MAX` (64) distinct sites, one line says further
  sites are suppressed, and they stay silent.
- **Duplicate ids.** The check tracks up to three quarters of
  `WLX_DBG_SITE_HITS_MAX` (512) widget sites a frame. Past that it stops
  checking for the rest of the frame and says so, once per context.
- **Without `WLX_DEBUG`.** There are no warnings, and the call does
  nothing.

### The default handler

With no handler installed, each distinct site (code, caller site, layout
site) prints once through [`WLX_ERROR_PRINT`](#wlx_error_print):

```
demo.c:88: wollix error: slot overrun: more children than slots in this layout (layout begun at demo.c:80)
```

Then, in a build **without** `NDEBUG`, the process aborts at the site, as
`assert()` did; in a build **with** `NDEBUG` the handler returns and the
call degrades per the table below. After `WLX_ERROR_SITES_MAX` distinct
sites the default prints one suppression line and stays silent.

### What each violation does after the report

| Violation | Code | Degradation |
|---|---|---|
| More children than slots in a fixed linear layout; `.pos` past the count | `WLX_ERR_SLOT_OVERRUN` | The child gets a zero-size rect at the layout's far edge, the layout's cursor stays where it was, and the child contributes nothing to CONTENT measurement |
| `wlx_grid_cell` outside the grid (a fixed grid's rows or any grid's columns; an auto grid grows its rows) | `WLX_ERR_GRID_BOUNDS` | The placement is ignored; the cursor stands |
| A grid cell fetched outside the grid (explicit, or auto-advance past a fixed grid's last row) | `WLX_ERR_GRID_BOUNDS` | Zero-size rect at the grid's far edge; cursor unchanged; no contribution |
| `wlx_layout_end` / `wlx_grid_end`, `wlx_scroll_panel_end`, `wlx_pop_id`, `wlx_pop_opacity` with nothing to pop | `WLX_ERR_UNBALANCED_END` | Returns; no stack is touched |
| `wlx_layout_end` / `wlx_grid_end` / `wlx_panel_end` on a scroll panel or overlay | `WLX_ERR_UNBALANCED_END` | Reported once, naming that container's begin; it is closed with its own end, so one container closes |
| `wlx_scroll_panel_end` / `wlx_overlay_end` with a container opened inside it still open | `WLX_ERR_UNBALANCED_END` | Reported once, naming the open container's begin; the containers inside are closed with their own ends, then the panel or overlay |
| `wlx_overlay_end` with no overlay open | `WLX_ERR_UNBALANCED_END` | Returns; nothing is closed (with no layout open at all it stays a hard assert) |
| `wlx_menu_end` with no menu open | `WLX_ERR_UNBALANCED_END` | Returns; nothing is closed |
| A layout still open at `wlx_end` | `WLX_ERR_UNBALANCED_END` | Reported once, naming the innermost open begin; a clip it (or a scroll panel) holds is released, the frame finishes, and the next `wlx_begin` resets the pool |
| An id still pushed at `wlx_end` (once every layout is closed) | `WLX_ERR_UNBALANCED_END` | Reported once; the next `wlx_begin` resets the id stack |
| A widget with no layout open | `WLX_ERR_NO_LAYOUT` | The widget takes the root rect (`ctx->rect`), as a root container does |
| `wlx_menu_item` or `wlx_submenu_begin` outside a menu body | `WLX_ERR_NO_LAYOUT` | Returns `false`: the item is not drawn and takes no slot; the submenu is closed |
| `wlx_layout_auto_slot`, `wlx_grid_auto_row_px`, `wlx_grid_cell` with no layout open, or inside a layout of the wrong kind; `wlx_slot_style` with no layout open | `WLX_ERR_NO_LAYOUT` / `WLX_ERR_BAD_ARGUMENT` | Returns |
| `wlx_list_clipper_begin` outside a scroll panel | `WLX_ERR_BAD_ARGUMENT` | The parent rect stands in for the viewport at offset 0: the rows that fit it are built |
| A slot, row or column count of `0` or above `WLX_MAX_SLOT_COUNT` (a negative `int`, converted) | `WLX_ERR_BAD_ARGUMENT` | Clamped to 1 |
| A `.span`, or a `wlx_grid_cell` `row_span` / `col_span`, above `WLX_MAX_SLOT_COUNT` (a negative `int` or `WLX_UNSET`, converted) | `WLX_ERR_BAD_ARGUMENT` | Takes one slot (one cell); a span of `0` takes one slot without a report |
| A non-positive auto slot, row or tile size; a variable-size auto layout child with no `wlx_layout_auto_slot_px` before it | `WLX_ERR_BAD_ARGUMENT` | 1 px |
| Positional `.pos` on a dynamic layout | `WLX_ERR_BAD_ARGUMENT` | Taken in sequence |
| A required pointer that is NULL in a widget that takes a slot (`wlx_inputbox` / `wlx_textarea` `buffer`, `wlx_slider` / `wlx_toggle` / `wlx_stepper_int` `value`, `wlx_stepper` `index`, `wlx_checkbox` `checked`, `wlx_radio` `active`, `wlx_dropdown` `selected`, `wlx_menu_button_begin` `open`) | `WLX_ERR_BAD_ARGUMENT` | The widget is drawn disabled on a stand-in value (empty, off, unselected, closed), keeps its slot so the widgets after it keep theirs, and returns `false` |
| A NULL `open` to `wlx_menu_begin` or `wlx_submenu_begin`, or a NULL `buffer` or `length` to `wlx_editor` | `WLX_ERR_BAD_ARGUMENT` | Returns `false` and draws nothing (the menus take no slot; the editor has no document to stand in for) |
| A dropdown with `options == NULL` and a nonzero count | `WLX_ERR_BAD_ARGUMENT` | Shows no options; the widget still runs |
| A `wlx_stepper` with `options == NULL` and a nonzero count | `WLX_ERR_BAD_ARGUMENT` | Drawn empty and disabled, `*index` left alone, as with a count of `0`, which is not reported |
| A `.step` below 1 on `wlx_stepper_int` | `WLX_ERR_BAD_ARGUMENT` | Counts as 1 |
| `.min_value` above `.max_value` on `wlx_slider` or `wlx_stepper_int` | `WLX_ERR_BAD_ARGUMENT` | The value takes `.max_value` |
| A `wlx_inputbox` / `wlx_textarea` buffer with no NUL inside `buffer_size` | `WLX_ERR_BAD_ARGUMENT` | The buffer is terminated at its last byte and the widget runs; nothing reads or writes past `buffer_size` |
| A `wlx_image` texture with `width` or `height` at most 0 (unloaded) | `WLX_ERR_BAD_ARGUMENT` | Nothing is drawn; the widget still takes its slot |
| More slots than `WLX_CONTENT_SLOTS_MAX` with CONTENT sizes | `WLX_ERR_LIMIT` | CONTENT tracking is off for that layout; its CONTENT slots take their minimum size |
| A grid with a CONTENT column and more columns than `WLX_CONTENT_SLOTS_MAX` | `WLX_ERR_LIMIT` | CONTENT tracking is off for that grid's columns, which take their minimum size; its rows are unaffected |
| A menu nested deeper than `WLX_MENU_STACK_MAX` | `WLX_ERR_LIMIT` | The begin returns `false` (closed) for that menu; the menus outside it stay open |
| No usable backend table at `wlx_begin` | `WLX_ERR_BACKEND` | Reported, then fatal (`WLX_HARD_ASSERT`): there is no frame without a table |
| `get_content_scale` returns a value outside `[WLX_CONTENT_SCALE_MIN, WLX_CONTENT_SCALE_MAX]`, or NaN | `WLX_ERR_BACKEND_ANSWER` | Reported at `wlx_begin`; the frame runs at 1.0 |
| `wlx_split_next` / `wlx_split_end` with no split open, or `wlx_split_end` without `wlx_split_next` | `WLX_ERR_UNBALANCED_END` | Reported; the call goes on (the structural damage of a missing or stray split call is reported in every build by the scroll-panel and layout ends) |
| A `measure_text_advances` chunk whose advances decrease (`WLX_DEBUG` builds only; negative `spacing` exempt) | `WLX_ERR_BACKEND_ANSWER` | Reported once per site; the chunk is clamped to non-decreasing (every unit edge inside it collapses onto the first value below it), and release builds clamp silently |
| A NULL input handler at `wlx_begin` | `WLX_ERR_BAD_ARGUMENT` | The frame runs with no input |
| A NULL call site (`file`) passed to a struct-form entry that derives an id (a widget, a container with `.interact`, `wlx_get_state_impl`) | `WLX_ERR_BAD_ARGUMENT` | The id hashes an empty path and the call goes on |

### Examples

```c
// Log and keep running, in every build.
static void on_wlx_error(const WLX_Error *e, void *user) {
    Log *log = user;
    log_error(log, "%s:%d: %s", e->file ? e->file : "wollix", e->line, e->message);
}
wlx_set_error_handler(&ctx, on_wlx_error, &app.log);

// Make release builds stop as well.
static void on_wlx_error_fatal(const WLX_Error *e, void *user) { (void)e; (void)user; abort(); }

// In a test: capture and assert.
static WLX_Error last; static int errors;
static void capture(const WLX_Error *e, void *user) { (void)user; last = *e; errors++; }
wlx_set_error_handler(&ctx, capture, NULL);
```

---

## Frame Lifecycle

### `wlx_begin`

```c
void wlx_begin(WLX_Context *ctx, WLX_Rect r, WLX_Input_Handler input_handler);
```

Start a new frame. Resets per-frame state, calls `input_handler(ctx)` to
populate `ctx->input`, and sets the root layout rect. If `ctx->theme` is NULL,
defaults to `&wlx_theme_dark`.

| Parameter | Description |
|-----------|-------------|
| `ctx` | The UI context |
| `r` | Root rect (typically the full window: `{0, 0, width, height}`) |
| `input_handler` | Callback that fills `ctx->input` (e.g. `wlx_process_raylib_input`) |

### `wlx_end`

```c
void wlx_end(WLX_Context *ctx);
```

End the frame. Finalizes interaction state for the next frame. Call after all
drawing and layout calls. A layout still open here is a contract error,
reported once with its begin site (see [Error Reporting](#error-reporting));
the frame still finishes.

Because deferred draw commands replay inside `wlx_end()`, keep it inside the
backend's active frame scope. In Raylib that means calling `wlx_end(ctx)`
before `EndDrawing()`.

### `wlx_content_scale`

```c
float wlx_content_scale(const WLX_Context *ctx);
```

This frame's device pixels per unit, as sampled from
`backend.get_content_scale` in `wlx_begin`: 1.0 before the first frame,
when the backend has no callback, or when its value was unusable. Read it
to choose a scaled image asset or to size drawing the application does
itself; the layout, the theme and every option field stay in units. See
[Coordinate space](#coordinate-space).

### `wlx_frame_delay`

```c
float wlx_frame_delay(const WLX_Context *ctx);
```

When the next frame is needed, read after `wlx_end`:

| Value | Meaning |
|-------|---------|
| `0` | Produce the next frame now |
| greater than `0` | No frame is needed for that many seconds unless input arrives |
| negative (`WLX_UNSET`) | Nothing is scheduled: only input needs a frame |

It reads `0` before the context's first `wlx_begin`. `wlx_begin` drops the
previous frame's requests, so from there to `wlx_end` it holds only what
the frame has asked for so far: negative in a frame that has asked for
nothing yet, the first frame included. The value is advice for
the application's loop. Producing a frame sooner is always correct, and the
library itself never waits or skips anything.

The delay is `0` when any of these holds for the frame that just ended:

- **Input.** The input the handler delivered differs from the previous
  frame's in its held state (the pointer position, the buttons and keys
  held, the modifiers, the composition string), or carries an event: a
  press on any button, wheel motion, a key press or repeat, committed text.
  An event counts on its own frame only; the frame after it is not due
  because the event is gone.
- **A request for now** (below).
- **A change in what was drawn.** The frame's backend draw calls, with
  their resolved positions, differ from the previous frame's. The first
  frame differs by definition.
- **The focus ring moved** to another widget or went away, also when nothing
  shows it: with `WLX_FOCUS_RING_THICKNESS` 0, or on a widget cropped out of
  view. The application may show the focus itself (`.out_focused`).

Otherwise it is the earliest timed request, or negative when there is
none. The core requests its own frames: a focused text widget asks for the
caret's next blink edge, a tooltip for the rest of its delay, and a drag
held past a text widget's edge for the next frame while the view can
still scroll toward it. An auto-height scroll panel that measured a new
content height, and a grid whose CONTENT column or row measured a new
size, ask for the next frame too: they lay out with the new size a frame
late, and the frame that measured it can draw just what the last one
drew.

The comparison sees what Wollix sends to the backend. It cannot see pixels
that change behind an unchanged texture handle, anything the application
draws itself, or data that will change what the next frame draws. Each of
those needs a request.

Each adapter has a helper that acts on the value:
[`wlx_raylib_wait_frame`](#wlx_raylib_wait_frame),
[`wlx_sdl3_wait_frame`](#wlx_sdl3_wait_frame) and
[`wlx_wasm_schedule_frame`](#wlx_wasm_schedule_frame). A loop of the
application's own reads it directly. The helpers take one context; an
application with several in one loop takes the smallest of their values
itself, counting a negative one as no deadline.
[Frames on demand](LAYOUT_MODEL.md#frames-on-demand) has the model.

### `wlx_request_frame`

```c
void wlx_request_frame(WLX_Context *ctx);
void wlx_request_frame_after(WLX_Context *ctx, float seconds);
```

Ask for the next frame now, or no later than `seconds` from now. A
non-positive or not-a-number `seconds` means now; an infinite one never
comes due and is no request.

A request can only bring the next frame sooner: the earliest wins, and a
later one never postpones it. Both are callable at any time on the
context's thread. A request made between `wlx_begin` and `wlx_end` becomes
part of that frame's [`wlx_frame_delay`](#wlx_frame_delay); one made after
`wlx_end` lowers the value at once. `wlx_begin` clears the requests of the
frame before, so a continuing animation asks again every frame.

A custom widget with its own timer, and an application that animates or
receives data between frames, call these so that a loop waiting on
`wlx_frame_delay` wakes for them. On the web a request made between frames
reaches the host only through
[`wlx_wasm_schedule_frame`](#wlx_wasm_schedule_frame), called right after
it. They are not thread-safe, as the context is not.

### `wlx_frame_time`

```c
float wlx_frame_time(const WLX_Context *ctx);
```

The time since the previous frame, in seconds: the one sample `wlx_begin`
took from `backend.get_frame_time`. Every read within a frame returns the
same value, and the backend is not called again.

It is real time. In a loop that waits between frames the wait is part of
it, so after a rest it can be seconds long. The core's timers and the
delays given to `wlx_request_frame_after` are measured against it, and an
application's timers stay right by subtracting it. An animation that a
long step would overshoot bounds its own step. Prefer it to the
platform's frame time: Raylib's `GetFrameTime` and `GetFPS` say little in
a loop that calls `wlx_raylib_wait_frame`.

### `wlx_text_input_area`

```c
WLX_Text_Input_Area wlx_text_input_area(const WLX_Context *ctx);
```

The composition anchor last pushed to the backend (see
[`WLX_Text_Input_Area`](#wlx_text_input_area)): `active` with the focused
editable text widget's caret line and caret offset, or inactive. A host
whose backend table has no `set_text_input_area` callback reads it after
`wlx_end` to start and stop the platform's text input and anchor its
candidate window itself.

### `wlx_text_composing`

```c
bool wlx_text_composing(const WLX_Context *ctx);
```

True while a text widget holds a composition string as a tentative span
in its buffer, as of the last widget that ran this frame. While it is
true the caller's buffer contains bytes the input method may still
replace or withdraw; an application that mirrors a buffer on every
change (live search, validation, autosave) can wait for it to turn false,
which it does on the commit or the cancel. See
[Composition input](WIDGETS.md#composition-input).

### Frame Loop Pattern

```c
while (!WindowShouldClose()) {
    wlx_begin(ctx, (WLX_Rect){0, 0, w, h}, wlx_process_raylib_input);
    BeginDrawing();
        ClearBackground((Color){ 27, 27, 27, 255 });  // match ctx.theme->background
        // ... wlx_layout_begin / widgets / wlx_layout_end ...
    wlx_end(ctx);  // replays deferred draw commands; must precede EndDrawing
    EndDrawing();
    wlx_raylib_wait_frame(ctx);  // optional: rest until a frame is needed
}
```

---

## Layout API

### `wlx_layout_begin`

```c
#define wlx_layout_begin(ctx, count, orient, ...options)
```

Push a fixed-slot linear layout onto the layout stack. Consumes one slot in the
parent layout.

| Parameter | Type | Description |
|-----------|------|-------------|
| `ctx` | `WLX_Context *` | The UI context |
| `count` | `size_t` | Number of child slots |
| `orient` | `WLX_Orient` | `WLX_HORZ` (left-to-right) or `WLX_VERT` (top-to-bottom) |

**Options** (`WLX_Layout_Opt`):

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `pos` | `int` | `WLX_UNSET` | Target slot in parent (unset = next) |
| `span` | `size_t` | `1` | Slots to occupy in parent |
| `padding` | `float` | `0` | Uniform inset on the slot |
| `sizes` | `const WLX_Slot_Size *` | `NULL` | Array of `count` slot sizes. `NULL` = equal division |
| `gap` | `float` | `0` | Spacing between adjacent slots, rounded to whole device pixels; a negative value (`WLX_UNSET` included) reads as `0` |
| `slot_back_color` | `WLX_Color` | `{0}` | Background fill drawn behind every slot |
| `slot_border_color` | `WLX_Color` | `{0}` | Border color drawn around every slot |
| `slot_border_width` | `float` | `0` | Border thickness in units (`0` = no border) |
| `arrow_nav` | `bool` | `false` | The arrow keys move the focus among the widgets inside. See [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys) |
| `id` | `const char *` | `NULL` | Scope ID: scopes all descendant widget and state IDs for the full layout body. Also keys any container-owned state. `NULL` = no scoping |
| `clip` | `bool` | `false` | Clip children to this layout's post-padding content rect (see [Layout clipping](#layout-clipping)) |
| `interact` | `uint32_t` | `0` | `WLX_Interact_Flags` opt-in (`HOVER`/`CLICK`/`KEYBOARD`). `0` = non-interactive (no query, no overhead). See [Interactive containers](#interactive-containers) |
| `interact_out` | `WLX_Interaction *` | `NULL` | When `interact != 0` and non-NULL, `begin` writes the resolved interaction here |
| `hover_back_color` | `WLX_Color` | `{0}` | Hover-variant background fill; replaces `back_color` while hovered. `{0}` = unset |
| `hover_border_color` | `WLX_Color` | `{0}` | Hover-variant uniform border color. `{0}` = unset |
| `hover_border_color_top/right/bottom/left` | `WLX_Color` | `{0}` | Hover-variant per-side border colors. `{0}` = unset |

#### Layout clipping

Set `clip = true` to contain a layout's children inside its content rect. A
scissor is begun on the post-padding inner rect at layout begin and released at
layout end — `wlx_layout_end` is the single owner of the release. The same
mechanism backs `wlx_panel_begin(.clip = true)`; both routes share one path.

```c
// Children that would overflow are cropped to the card's inner rect.
wlx_layout_begin(ctx, 1, WLX_VERT, .clip = true,
    .back_color = glass_fill, .roundness = 0.10f, .padding = 12);
    wlx_label(ctx, very_long_value, .font_size = 48);
wlx_layout_end(ctx);
```

Contract and boundary rules:

- **Boundary.** The clip rect is the layout's post-padding content rect — the
  value returned by `wlx_parent_rect()` immediately after the begin.
- **Effect cropping.** The container's own chrome (background, border, glow,
  shadow) is recorded *before* the scissor begins, so a clipped container is
  never cropped by its own clip. A *child's* glow/shadow *is* inside the clip
  and is cropped to the parent content rect. If you need a child effect to bleed
  outside, do not set `clip = true` on the parent.
- **Nesting / intersection.** Every clip source intersects the active clip
  before installing, so a clip layout inside a scroll panel (or another clip
  layout) never widens the visible region; children are constrained to the
  intersection of all active clips.
- **Input.** The clip rect bounds the pointer as well. A child's hit zone is
  its rect intersected with every enclosing clip of its layer (clip layouts,
  scroll panel viewports, an overlay's own rect), so the cropped part of a
  widget cannot be hovered, pressed, dragged, focus-ringed or anchor a
  tooltip, the same rule scroll panel viewports already follow. A scroll
  panel inside a clip layout is scissored to the intersection, and the clip
  is re-armed after the panel ends. A scroll panel takes the wheel only over
  the visible part of its viewport by the same rule. A widget that a `.clip`
  layout crops away entirely is not a Tab stop; one scrolled out of a scroll
  panel is, since the panel scrolls to it (`.follow_focus`).
- **Backend contract.** Clipping records `SCISSOR_BEGIN`/`SCISSOR_END` into the
  deferred command buffer and the replay calls the backend's `begin_scissor` /
  `end_scissor`, which are required callbacks (the frame-start readiness check
  rejects a backend without them). Hit zones are bounded by the clip rect in
  the core, independently of what the backend draws.
- **Cost.** Each clip adds one scissor begin/end pair and can break draw
  batching, so it is opt-in. Grids do not currently expose `clip`; wrap a grid
  in a `clip` layout if you need grid-cell containment.

#### Per-side container decor

`WLX_Layout_Opt`, `WLX_Grid_Opt`, `WLX_Grid_Auto_Opt`, and `WLX_Panel_Opt`
carry the same eight per-side fields as bordered widgets —
`border_color_top/right/bottom/left` and
`border_width_top/right/bottom/left` — alongside the uniform `back_color`,
`border_color`, `border_width`, and `roundness`. The sentinel rules and the
sharp-stroke caveat are identical to the widget border fields documented under
[`WLX_BORDER_FIELDS`](#wlx_border_fields--wlx_border_defaults): a per-side color
`{0}` inherits `border_color`, a per-side width `< 0` inherits `border_width`,
and `0` switches that edge off. To make a container's own border or background
react to hover, see [Interactive containers](#interactive-containers).

This lets a container express a two-tone bevel (per-side color) or a
single-edge accent bar (per-side width) declaratively, with the chrome kept
inside the container's own draw range:

```c
// Glass bevel: light top/left, dark bottom/right.
wlx_layout_begin(ctx, 1, WLX_VERT,
    .back_color = glass_fill, .roundness = 0.10f, .rounded_segments = 8,
    .border_color_top = edge_light, .border_color_left = edge_light,
    .border_color_bottom = edge_dark, .border_color_right = edge_dark,
    .border_width_top = 1, .border_width_left = 1,
    .border_width_bottom = 1, .border_width_right = 1);

// Single left accent bar (other three edges off).
wlx_layout_begin(ctx, 1, WLX_VERT,
    .border_color_left = accent, .border_width_left = 2,
    .border_width_top = 0, .border_width_right = 0, .border_width_bottom = 0);
```

#### Interactive containers

Set `interact` to a combination of `WLX_INTERACT_HOVER`, `WLX_INTERACT_CLICK`,
and `WLX_INTERACT_KEYBOARD` to make a multi-child container hover/click-reactive
without a separate probe widget. `begin` resolves the interaction on the
container rect (using the container's scope id), styles its own chrome from the
hover-variant colors, and writes the raw `WLX_Interaction` through `interact_out`
for child styling and side effects. `interact = 0` (the default) skips the query
entirely, so non-interactive containers are unchanged.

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

Rules:

- **Color-only, replace semantics.** Each non-zero `hover_*` twin replaces its
  base color while hovered; a `{0}` twin keeps the base. There are no
  hover-variant width, gradient, shadow, or glow fields. An *appearing* border is
  expressed with a constant width plus a transparent (`{0}`) base color that
  toggles to an accent `hover_*` color, as in the example above.
- **Id stability.** The interaction id is `mix(hash(file, line) ^ id_stack_hash)` with the
  container scope folded in (the same rule `wlx_get_state` uses), so give
  reusable row/card functions a per-instance `.id`.
- **Supported flags.** `HOVER`, `CLICK`, and `KEYBOARD`. `FOCUS` and `DRAG` are
  not supported on containers.
- **Interactive children win the press.** Press and hover ownership is
  topmost-wins: the innermost candidate under the pointer - the
  latest query at that point - owns them, so a `wlx_button` inside a `CLICK`
  container fires its own click and the container reports `clicked` only for
  presses on its own non-interactive area (labels, `wlx_widget` boxes, images,
  separators, progress, disabled widgets). Give the container `CLICK` for the composite region and let
  child buttons keep theirs.

### `wlx_layout_begin_auto`

```c
#define wlx_layout_begin_auto(ctx, orient, slot_px, ...options)
```

Push a dynamic layout whose slot count grows as children are added.

| Parameter | Type | Description |
|-----------|------|-------------|
| `ctx` | `WLX_Context *` | The UI context |
| `orient` | `WLX_Orient` | `WLX_HORZ` or `WLX_VERT` |
| `slot_px` | `float` | Fixed size per slot, in units. `0` = variable (use `wlx_layout_auto_slot()` or `wlx_layout_auto_slot_px()`) |

### `wlx_layout_auto_slot`

```c
void wlx_layout_auto_slot(WLX_Context *ctx, WLX_Slot_Size size);
```

Resolve a `WLX_Slot_Size` to pixels and set it as the **next** slot size in the
enclosing dynamic layout. Call immediately before the widget that should receive
this size. The resolved pixel value is consumed automatically when the next
child takes its slot.

| Parameter | Type | Description |
|-----------|------|-------------|
| `ctx` | `WLX_Context *` | The UI context |
| `size` | `WLX_Slot_Size` | Any slot size — `WLX_SLOT_PX`, `WLX_SLOT_PCT`, `WLX_SLOT_FLEX`, `WLX_SLOT_FILL`, etc. |

**Resolution rules:**

| Kind | Resolution |
|------|------------|
| `WLX_SIZE_PIXELS` | Exact value in units |
| `WLX_SIZE_PERCENT` | `value × total / 100` where total is the layout rect width (HORZ) or height (VERT) |
| `WLX_SIZE_FILL` | `value × viewport` (scroll panel viewport, or layout rect if none) |
| `WLX_SIZE_FLEX` | **Greedy:** consumes all remaining space (`total − used`). Only the *last* FLEX slot in the layout gets the correct split — multiple FLEX slots do **not** share proportionally. |
| `WLX_SIZE_AUTO` | Same as FLEX (greedy remaining space) |
| `WLX_SIZE_CONTENT` | Uses `size.value` directly (pre-resolved externally, or 0) |

Min/max constraints from the `WLX_Slot_Size` are applied after resolution.

**Example — PX header, FLEX body, PX footer:**

```c
wlx_layout_begin_auto(ctx, WLX_VERT, 0);
    wlx_layout_auto_slot(ctx, WLX_SLOT_PX(44));
    render_header(ctx);
    wlx_layout_auto_slot(ctx, WLX_SLOT_FLEX(1));  // fill remaining
    render_body(ctx);
    wlx_layout_auto_slot(ctx, WLX_SLOT_PX(24));
    render_footer(ctx);
wlx_layout_end(ctx);
```

> **Note:** FLEX is greedy in dynamic layouts. For proportional multi-FLEX
> splitting, use a static layout (`wlx_layout_begin_s`) instead.

Short alias: `layout_auto_slot(ctx, size)`

### `wlx_layout_auto_slot_px`

```c
void wlx_layout_auto_slot_px(WLX_Context *ctx, float px);
```

Convenience wrapper — equivalent to
`wlx_layout_auto_slot(ctx, WLX_SLOT_PX(px))`.

Override the size (in units) of the **next** slot in the enclosing dynamic layout.
Call immediately before the widget whose size differs from the layout's global
`slot_px`. Consumed automatically.

### `wlx_layout_end`

```c
void wlx_layout_end(WLX_Context *ctx);
```

Pop the current layout from the stack. Every `wlx_layout_begin` / `wlx_layout_begin_auto`
/ `wlx_grid_begin` / `wlx_grid_begin_auto` must have a matching `wlx_layout_end` (or
`wlx_grid_end`). An end with nothing to pop is a contract error: reported
(see [Error Reporting](#error-reporting)) and returned from without
touching the stack. On a scroll panel or an overlay it is reported too, and
that container is closed with its own end (`WLX_Layout_Owner`).

---

## Grid API

### `wlx_grid_begin`

```c
#define wlx_grid_begin(ctx, rows, cols, ...options)
```

Push a fixed-size grid layout.

| Parameter | Type | Description |
|-----------|------|-------------|
| `ctx` | `WLX_Context *` | The UI context |
| `rows` | `size_t` | Number of rows |
| `cols` | `size_t` | Number of columns |

**Options** (`WLX_Grid_Opt`):

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `pos` | `int` | `WLX_UNSET` | Target slot in parent |
| `span` | `size_t` | `1` | Slots to occupy in parent |
| `padding` | `float` | `0` | Uniform inset on the slot |
| `back_color` | `WLX_Color` | `{0}` | Background fill drawn behind the whole grid |
| `border_color` | `WLX_Color` | `{0}` | Border color for the whole grid container |
| `border_width` | `float` | `0` | Border thickness in units for the whole grid container |
| `roundness` | `float` | `0` | Rounded corner factor (fraction of shorter side) for the grid container |
| `corner_radius` | `float` | `0` | Absolute corner radius in units; `> 0` overrides `roundness`, `0` = unset |
| `rounded_segments` | `int` | `0` | Segment count for rounded corners (`0` = theme default) |
| `rounded_corners` | `int` | `0` | `WLX_CORNERS_*` mask of which corners use the radius; `0` = all four. Omitted corners are squared off (fill only) |
| `gap` | `float` | `0` | Spacing between adjacent cells, rounded to whole device pixels; a negative value reads as `0` |
| `row_sizes` | `const WLX_Slot_Size *` | `NULL` | Array of `rows` row sizes. `NULL` = equal division. Supports `WLX_SLOT_CONTENT` (with min/max) for rows that adapt to the tallest one-row cell per row (one-frame delay). With a CONTENT row, at most 32 rows. |
| `col_sizes` | `const WLX_Slot_Size *` | `NULL` | Array of `cols` column sizes. `NULL` = equal division. Supports `WLX_SLOT_CONTENT` (with min/max) for columns that fit the widest one-column cell per column: its explicit `.width`, else its intrinsic width (one-frame delay). With a CONTENT column, at most 32 columns. |
| `slot_back_color` | `WLX_Color` | `{0}` | Background fill drawn behind every cell |
| `slot_border_color` | `WLX_Color` | `{0}` | Border color drawn around every cell |
| `slot_border_width` | `float` | `0` | Border thickness in units (`0` = no border) |
| `arrow_nav` | `bool` | `false` | The arrow keys move the focus among the widgets inside. See [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys) |
| `id` | `const char *` | `NULL` | Scope ID: scopes all descendant widget and state IDs for the full grid body. `NULL` = no scoping |

Use `border_*` to decorate the outer grid rect and `slot_border_*` to decorate each cell independently.

### `wlx_grid_begin_auto`

```c
#define wlx_grid_begin_auto(ctx, cols, row_px, ...options)
```

Push a dynamic grid whose row count grows as children are added.

| Parameter | Type | Description |
|-----------|------|-------------|
| `ctx` | `WLX_Context *` | The UI context |
| `cols` | `size_t` | Fixed number of columns |
| `row_px` | `float` | Fixed row height in units |

**Options** (`WLX_Grid_Auto_Opt`):

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `pos` | `int` | `WLX_UNSET` | Target slot in parent |
| `span` | `size_t` | `1` | Slots to occupy in parent |
| `padding` | `float` | `0` | Uniform inset |
| `back_color` | `WLX_Color` | `{0}` | Background fill drawn behind the whole grid |
| `border_color` | `WLX_Color` | `{0}` | Border color for the whole grid container |
| `border_width` | `float` | `0` | Border thickness in units for the whole grid container |
| `roundness` | `float` | `0` | Rounded corner factor (fraction of shorter side) for the grid container |
| `corner_radius` | `float` | `0` | Absolute corner radius in units; `> 0` overrides `roundness`, `0` = unset |
| `rounded_segments` | `int` | `0` | Segment count for rounded corners (`0` = theme default) |
| `rounded_corners` | `int` | `0` | `WLX_CORNERS_*` mask of which corners use the radius; `0` = all four. Omitted corners are squared off (fill only) |
| `gap` | `float` | `0` | Spacing between adjacent cells, rounded to whole device pixels; a negative value reads as `0` |
| `col_sizes` | `const WLX_Slot_Size *` | `NULL` | Array of `cols` column sizes. Supports `WLX_SLOT_CONTENT` (with min/max): the column fits the widest one-column cell among the rows laid out in the frame (one-frame delay; at most 32 columns) |
| `slot_back_color` | `WLX_Color` | `{0}` | Background fill drawn behind every cell |
| `slot_border_color` | `WLX_Color` | `{0}` | Border color drawn around every cell |
| `slot_border_width` | `float` | `0` | Border thickness in units (`0` = no border) |
| `arrow_nav` | `bool` | `false` | The arrow keys move the focus among the widgets inside. See [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys) |
| `id` | `const char *` | `NULL` | Scope ID: scopes all descendant widget and state IDs for the full grid body. `NULL` = no scoping |

Use `border_*` to decorate the outer grid rect and `slot_border_*` to decorate each cell independently.

### `wlx_grid_begin_auto_tile`

```c
#define wlx_grid_begin_auto_tile(ctx, tile_w, tile_h, ...options)
```

Convenience: tile grid where the column count is derived from `tile_w`.
Equivalent to `cols = floor(available_width / tile_w)` then
`wlx_grid_begin_auto(ctx, cols, tile_h, ...)`, with one difference:
`WLX_SLOT_CONTENT` in `col_sizes` is not measured here and takes its
minimum, because the column count itself comes from the width.

| Parameter | Type | Description |
|-----------|------|-------------|
| `tile_w` | `float` | Desired tile width in units |
| `tile_h` | `float` | Desired tile height in units |

### `wlx_grid_cell`

```c
#define wlx_grid_cell(ctx, row, col, ...options)
```

Override the auto-advance cursor so the **next** child occupies a specific cell.
A cell or span outside the grid is a contract error: reported (see
[Error Reporting](#error-reporting)) and ignored, the cursor standing. On an
auto grid (`wlx_grid_begin_auto`) the rows are not a bound: a placement on a
row not grown yet grows the grid to it; only the columns and
`WLX_MAX_SLOT_COUNT` bound it.

| Parameter | Type | Description |
|-----------|------|-------------|
| `row` | `int` | Target row index |
| `col` | `int` | Target column index |

**Options** (`WLX_Slot_Style_Opt`):

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `row_span` | `size_t` | `1` | Number of rows to span (`0` spans one; above `WLX_MAX_SLOT_COUNT` is reported and spans one). A cell that spans several rows sizes no `WLX_SLOT_CONTENT` row and adds nothing to the content height the grid reports to its parent |
| `col_span` | `size_t` | `1` | Number of columns to span (same rule). A cell that spans several columns sizes no `WLX_SLOT_CONTENT` column |
| `back_color` | `WLX_Color` | `{0}` | One-shot background fill for this cell only |
| `border_color` | `WLX_Color` | `{0}` | One-shot border color for this cell only |
| `border_width` | `float` | `0` | One-shot border thickness for this cell only |

### `wlx_slot_style`

```c
#define wlx_slot_style(ctx, ...options)
```

Set a one-shot style override for the **next** slot of the enclosing layout:
the next slot of a linear layout, or the next cell of a grid. Call
immediately before the widget that should receive the override. The override
is consumed and reset after that slot's rect is computed; later slots revert
to the uniform decoration (or none if none is set). A new style replaces any
pending one, all three fields, zero included; `wlx_grid_cell` sets the next
cell's style the same way, so a cell placed without a style clears an
earlier `wlx_slot_style`.

**Options** (`WLX_Slot_Style_Opt`): decoration fields only (`row_span`/`col_span` are ignored).

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `back_color` | `WLX_Color` | `{0}` | Background fill for this slot |
| `border_color` | `WLX_Color` | `{0}` | Border color for this slot |
| `border_width` | `float` | `0` | Border thickness in units |

### `wlx_grid_auto_row_px`

```c
void wlx_grid_auto_row_px(WLX_Context *ctx, float px);
```

Override the height (in units) of the **next** row in the enclosing dynamic grid.
Call immediately before the first widget of the row whose height differs from
the grid's default `row_px`.

### `wlx_grid_end`

```c
#define wlx_grid_end(ctx) wlx_layout_end(ctx)
```

Alias for `wlx_layout_end(ctx)`.

---

## Slot Size Macros

Construct `WLX_Slot_Size` values for use in `sizes` / `row_sizes` / `col_sizes`
arrays. In C each macro is a compound literal (an expression, not a constant
expression): an automatic array may use them, but an object with static
storage duration takes the brace form, `{ WLX_SIZE_PIXELS, 44, 0, 0 }`; gcc
and clang accept the literal there as an extension, MSVC does not.

### Basic variants

| Macro | Description |
|-------|-------------|
| `WLX_SLOT_AUTO` | Equal division of remaining space |
| `WLX_SLOT_PX(px)` | Fixed size in units |
| `WLX_SLOT_PCT(pct)` | Percentage of parent (0–100) |
| `WLX_SLOT_FLEX(weight)` | Flex weight — proportional share of remaining space |
| `WLX_SLOT_FILL` | Fill entire viewport (scroll panel or layout rect) |
| `WLX_SLOT_CONTENT` | Measured from child content (frame-delayed) |

### Fill variants

| Macro | Description |
|-------|-------------|
| `WLX_SLOT_FILL` | Fill entire viewport (scroll panel or layout rect) |
| `WLX_SLOT_FILL_PCT(pct)` | Fill `pct`% of viewport |
| `WLX_SLOT_FILL_MIN(lo)` | Fill viewport with minimum |
| `WLX_SLOT_FILL_MAX(hi)` | Fill viewport with maximum |
| `WLX_SLOT_FILL_MINMAX(lo, hi)` | Fill viewport with both min and max |

In a grid's `row_sizes` and `col_sizes` the viewport is the grid itself:
`WLX_SLOT_FILL` is the grid's whole height (or width), gaps included, and
`WLX_SLOT_FILL_PCT(pct)` that share of it. A `FILL` row beside any other row
therefore overflows the grid or leaves the others nothing; `WLX_DEBUG`
reports it.

### Content variants

| Macro | Description |
|-------|-------------|
| `WLX_SLOT_CONTENT` | Size measured from child content (frame-delayed) |
| `WLX_SLOT_CONTENT_MIN(lo)` | Content-sized with minimum |
| `WLX_SLOT_CONTENT_MAX(hi)` | Content-sized with maximum |
| `WLX_SLOT_CONTENT_MINMAX(lo, hi)` | Content-sized with both min and max |

### Constrained variants

| Macro | Description |
|-------|-------------|
| `WLX_SLOT_PX_MINMAX(px, lo, hi)` | Fixed units with min/max clamp |
| `WLX_SLOT_PCT_MINMAX(pct, lo, hi)` | Percentage with min/max clamp |
| `WLX_SLOT_FLEX_MIN(weight, lo)` | Flex with minimum |
| `WLX_SLOT_FLEX_MAX(weight, hi)` | Flex with maximum |
| `WLX_SLOT_FLEX_MINMAX(weight, lo, hi)` | Flex with both min and max |
| `WLX_SLOT_AUTO_MIN(lo)` | Auto with minimum |
| `WLX_SLOT_AUTO_MAX(hi)` | Auto with maximum |
| `WLX_SLOT_AUTO_MINMAX(lo, hi)` | Auto with both min and max |

**Example:**

```c
WLX_Slot_Size sizes[] = {
    WLX_SLOT_PX(200),        // sidebar: fixed 200px
    WLX_SLOT_FLEX(1),        // content: fill remaining space
    WLX_SLOT_PX(100),        // panel: fixed 100px
};
wlx_layout_begin(ctx, 3, WLX_HORZ, .sizes = sizes);
```

### `WLX_SIZES`

```c
#define WLX_SIZES(...)
```

Auto-counting slot sizes helper. Expands to **two** comma-separated values:
the element count and a `WLX_Slot_Size[]` compound literal. Designed to be
passed to `wlx_layout_begin_s()` so you never need to manually count slots:

```c
wlx_layout_begin_s(ctx, WLX_VERT,
    WLX_SIZES(WLX_SLOT_PX(44), WLX_SLOT_FLEX(1), WLX_SLOT_PX(24)),
    .padding = 4);
```

Adding or removing entries automatically updates the slot count — no manual
counting needed.

> **Note:** arguments are evaluated twice (once in `sizeof`, once in the
> literal). Only use with side-effect-free expressions — all `WLX_SLOT_*`
> macros are safe.

### `wlx_layout_begin_s`

```c
#define wlx_layout_begin_s(ctx, orient, count_val, sizes_ptr, ...)
```

Layout with auto-counted sizes. Equivalent to `wlx_layout_begin` but the
count is derived from `WLX_SIZES()` instead of being passed manually.
The `WLX_SIZES(...)` argument expands into `count_val` and `sizes_ptr`.
Trailing options (`.padding`, `.pos`, `.span`, etc.) are passed through.

```c
// These two are equivalent:
wlx_layout_begin(ctx, 2, WLX_HORZ,
    .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(200), WLX_SLOT_FLEX(1) });

wlx_layout_begin_s(ctx, WLX_HORZ,
    WLX_SIZES(WLX_SLOT_PX(200), WLX_SLOT_FLEX(1)));
```

---

## Interaction & State

### Identity Model

Wollix uses one shared hash formula for all identity purposes:

```
id = mix(hash(file, line) ^ id_stack_hash)
```

`mix` is a full-avalanche finalizer, and the ID stack hash is itself mixed
per push from a nonzero seed, so a source-line step can never be undone by
a pushed value, a push of `0` differs from no push, and stacks of different
depth never coincide. Ids are `WLX_Id` (64-bit on every target) and are
not stable across builds.

Three conceptual roles map onto this formula:

| Role | What it identifies | How it is set |
|------|--------------------|---------------|
| **Widget ID** | A single immediate-mode call site | Derived automatically from `__FILE__`/`__LINE__` inside every widget macro |
| **State ID** | Key for `wlx_get_state()` persistent data | Same formula; call-site stability keeps data alive across frames |
| **Scope ID** | Container-level id that disambiguates all descendants | Set via `.id` on container option structs; pushed at begin, popped at end automatically |

**v0.x rule:** container `.id` acts as both Scope ID and State ID for the
container itself. A separate `.state_id` field is deferred until state and
scope need to diverge in practice.

**Repeated containers:** Without a `.id`, two instances of the same container
at the same call site share an id stack context, so descendant widgets from
identical source lines inside both instances will collide (same ID). Set `.id`
to a distinct string on each instance to isolate descendants.

```c
// Two inspector panels with isolated descendant state:
wlx_panel_begin(&ctx, .id = "inspector_A");
    wlx_button(&ctx, "Save");   // ID scoped under "inspector_A"
wlx_panel_end(&ctx);

wlx_panel_begin(&ctx, .id = "inspector_B");
    wlx_button(&ctx, "Save");   // different ID even from the same source line
wlx_panel_end(&ctx);
```

### `wlx_get_interaction`

```c
#define wlx_get_interaction(ctx, rect, flags)
WLX_Interaction wlx_get_interaction_impl(
    WLX_Context *ctx, WLX_Rect rect, uint32_t flags,
    const char *file, int line
);
```

Unified interaction handler. Returns a `WLX_Interaction` struct describing the
current hover/press/click/focus/drag state for the given rect.

Interaction IDs are derived from the call site and the ID stack, the same
derivation as state IDs. The macro supplies its own `__FILE__` / `__LINE__`;
`wlx_get_interaction_impl` takes a site explicitly, as a custom widget
passes its caller's. A source line reached more than once
in a frame yields one id, so wrap each repetition in `wlx_push_id` /
`wlx_pop_id`; `WLX_DEBUG` builds warn once per such site.

| Parameter | Description |
|-----------|-------------|
| `ctx` | The UI context |
| `rect` | The widget's screen rect |
| `flags` | Bitwise OR of `WLX_Interact_Flags` |
| `file`, `line` | Call-site (passed automatically by widget macros) |

Typically not called directly — widgets call it internally.

### `wlx_get_state`

```c
#define wlx_get_state(ctx, type)
// Expands to: wlx_get_state_impl(ctx, sizeof(type), __FILE__, __LINE__)
```

Returns a `WLX_State` handle with a pointer to zero-initialized persistent data
of the given `type`. The data survives across frames under the lifetime rules
listed at `WLX_State`: valid through the frame, kept while requested within
`WLX_STATE_MIN_AGE` frames, reclaimable only above `WLX_STATE_EVICT_THRESHOLD`
entries or through `wlx_state_prune`, back zeroed afterwards, never owning
resources.

State IDs use call-site `file`/`line` plus the ID stack, so they are stable
across frames. Use exactly **one** call per
widget instance per frame: a second request for one id in the same frame
returns the same block, so two instances silently share it. Under
`WLX_DEBUG` that second request is reported, once per call site, with a
hint to wrap the repeat in `wlx_push_id` / `wlx_pop_id` or give its
container an `.id`. A widget's interaction and its state share one id, so
requesting both does not count as a repeat.

```c
typedef struct { float scroll_y; int page; } MyState;

WLX_State s = wlx_get_state(ctx, MyState);
MyState *state = (MyState *)s.data;
state->page = 1;  // persists across frames under the lifetime rules above
```

### `wlx_state_prune`

```c
size_t wlx_state_prune(WLX_Context *ctx, uint32_t max_age);
```

Reclaims every persistent state entry not requested for `max_age` frames
(clamped to at least 1, so an entry requested in the current frame always
survives) and returns the number reclaimed. The editor line index and the
undo journal of a reclaimed widget go with it. This is the deterministic
release point an application may use instead of, or as well as, the
automatic sweep: after a route change, say. It may be called inside or
between frames; the `data` pointers of surviving entries do not move.
Between frames, `max_age` counts the frames since the one that just ended
(1 keeps exactly that frame's entries). Inside a frame the current frame
counts, so call it after the widgets whose state it must keep have run.
The automatic sweep runs at `wlx_begin` before the frame counter
advances, so `WLX_STATE_MIN_AGE` likewise counts complete frames of
absence; it must be at least 1 (a smaller value does not compile).

### `wlx_push_id` / `wlx_pop_id`

```c
void wlx_push_id(WLX_Context *ctx, WLX_Id id);
void wlx_pop_id(WLX_Context *ctx);
```

Low-level escape hatch that pushes an arbitrary integer onto the ID stack.
Pushing `0` is a real push, and the same values pushed in a different order
or at a different depth give a different stack. A `wlx_pop_id` with nothing
to pop is a contract error: reported (see
[Error Reporting](#error-reporting)) and returned from, and so is an id still
pushed when `wlx_end` runs.
Prefer setting `.id` on container option structs (Scope ID) for
container-body disambiguation. Use `wlx_push_id`/`wlx_pop_id` directly only
for loop-level or reusable-function-level disambiguation that container `.id`
does not cover.

```c
for (int i = 0; i < count; i++) {
    wlx_push_id(ctx, i);
        if (wlx_button(ctx, items[i].name)) { /* ... */ }
    wlx_pop_id(ctx);
}
```

### `wlx_push_opacity` / `wlx_pop_opacity` / `wlx_opacity`

```c
void  wlx_push_opacity(WLX_Context *ctx, float opacity);
void  wlx_pop_opacity(WLX_Context *ctx);
float wlx_opacity(const WLX_Context *ctx);
```

Region-level opacity stack. `wlx_push_opacity` multiplies `opacity` with the
current stack top and pushes the product. `wlx_pop_opacity` restores the
previous level. `wlx_opacity` returns the current effective opacity from
the stack (independent of `theme->opacity`).

The effective opacity applied to a draw command is the product of
`widget.opacity × theme.opacity × stack_opacity`. Every `push` must be
paired with a matching `pop` before the enclosing frame ends.

```c
wlx_push_opacity(ctx, 0.4f);
    wlx_label(ctx, "Dimmed section", .font_size = 14);
    wlx_button(ctx, "Disabled-looking");
wlx_pop_opacity(ctx);
```

See [OPACITY.md](OPACITY.md) for the full opacity model and more examples.

---

## Input Queries

### `wlx_is_key_down`

```c
bool wlx_is_key_down(WLX_Context *ctx, WLX_Key_Code key);
```

Returns `true` if the key is currently held down.

### `wlx_is_key_pressed`

```c
bool wlx_is_key_pressed(WLX_Context *ctx, WLX_Key_Code key);
```

Returns `true` for one frame when the key is first pressed. An arrow that moved the
keyboard focus in a container with `.arrow_nav`, or in an open dropdown or menu, is
used up and not reported, here and by `wlx_is_key_actuated`; `wlx_is_key_down` still
reports it.

### `wlx_is_key_actuated`

```c
bool wlx_is_key_actuated(WLX_Context *ctx, WLX_Key_Code key);
```

Returns `true` on the initial press **and** on every OS auto-repeat tick
(`keys_pressed || keys_repeated`). Use for actions that should repeat while a
key is held (deletion, caret movement).

### `wlx_mod_down`

```c
bool wlx_mod_down(WLX_Context *ctx, uint32_t mask);
```

Returns `true` when **all** `WLX_Key_Mod` bits in `mask` are currently held.

### `wlx_mod_command_down`

```c
bool wlx_mod_command_down(WLX_Context *ctx);
```

Returns `true` when the platform's editing command modifier is held:
`WLX_MOD_SUPER` (Cmd) where [`wlx_command_is_super`](#wlx_command_is_super),
`WLX_MOD_CTRL` with `WLX_MOD_ALT` up elsewhere. Ctrl+Alt is AltGr on Windows
(browsers, SDL3 and GLFW report it that way) and types the layout's character,
so it is not an editing chord. The clipboard, select-all and undo / redo chords of the text widgets,
and the command-modified HOME / END, route through this helper.

### `wlx_command_is_super`

```c
bool wlx_command_is_super(WLX_Context *ctx);
```

Returns `true` when the command key is Cmd: in an Apple build, and in a web build
opened in a browser on a Mac, an iPad or an iPhone. Use it to show a shortcut to
the user:

```c
char hint[32];
snprintf(hint, sizeof hint, "%s+F: find", wlx_command_is_super(ctx) ? "Cmd" : "Ctrl");
wlx_label(ctx, hint);
```

- **Whether the key is held** is `wlx_mod_command_down`.
- **Ask during a frame.** A web build does not know the answer before its first
  frame and returns `false`.
- **The name of the key is yours.** Keyboards in other languages have other names
  for Ctrl, and a Mac menu shows a symbol.

### `wlx_focused_id`

```c
WLX_Id wlx_focused_id(WLX_Context *ctx);
```

Id of the widget holding the keyboard (Tab) focus ring, or `0`. Compare
against `WLX_Interaction.id` in a custom widget; a built-in widget reports the
ring through its `.out_focused` option. Tab / Shift-Tab move it through the previous
frame's Tab stops in declaration order (topmost layer only, wrapping at both
ends), and so does a widget that asks for the focus (`.take_focus`, or
`WLX_INTERACT_TAKE_FOCUS`), except that a text field takes it only when it is
already showing; the scroll panels around the widget scroll to it. Any pointer press clears it (a Tab in the same frame does not move it),
and so does Escape with nothing active; a widget that stops being declared
releases it at `wlx_end`. While non-zero, `wlx_end` draws an accent outline
around the focused widget's rect (`WLX_FOCUS_RING_THICKNESS` /
`WLX_FOCUS_RING_GAP`, `#ifndef`-overridable; color `theme->accent`).
Independent of `WLX_Interaction.focused`, which keeps its typing-focus
meaning.

### `wlx_feedback`

```c
typedef struct {
    bool focus_moved;
    bool activated;
    bool changed;
} WLX_Feedback;

WLX_Feedback wlx_feedback(const WLX_Context *ctx);
```

What the user did in this frame, for an application that answers with a sound:

| Field | True when |
|-------|-----------|
| `focus_moved` | Tab or an arrow key moved the focus ring to another widget, or made it appear |
| `activated` | A button, a menu item, the face of a dropdown or a menu button, the option a dropdown already has, a container with `.interact`, or a widget of the application's own that queries `wlx_get_interaction` was clicked, with the mouse or a key |
| `changed` | The user gave a checkbox, toggle, radio button, slider, stepper or dropdown a new value |

Read it after the frame's last widget, before or after `wlx_end`; `wlx_begin` clears
it. One action sets one flag, in one frame. What the application or a popup does by
itself sets none. The example and the details are in
[Widgets - Sounds](WIDGETS.md#sounds).

### `wlx_is_mouse_down` / `wlx_is_mouse_pressed`

```c
typedef enum { WLX_MOUSE_LEFT, WLX_MOUSE_RIGHT, WLX_MOUSE_MIDDLE } WLX_Mouse_Button;

bool wlx_is_mouse_down(WLX_Context *ctx, WLX_Mouse_Button button);
bool wlx_is_mouse_pressed(WLX_Context *ctx, WLX_Mouse_Button button);
```

Raw button state from `ctx->input`, mirroring `wlx_is_key_down` /
`wlx_is_key_pressed`: `_down` is the button's state this frame, `_pressed`
its one-frame press edge. A value outside `WLX_Mouse_Button` reads false.
`WLX_Interaction.clicked` is another event, a completed click on a widget.
For "did the right press land on *this* widget" use
`WLX_Interaction.right_clicked`, which goes through the topmost-wins
arbitration; these helpers are for context-free checks.

### `wlx_clipboard_set_text`

```c
void wlx_clipboard_set_text(WLX_Context *ctx, const char *text, size_t len);
```

Writes a byte slice to the system clipboard through the backend's
`clipboard_set` hook. Safe no-op when the hook or `text` is `NULL`.

### `wlx_clipboard_get_copy`

```c
size_t wlx_clipboard_get_copy(WLX_Context *ctx, char *out, size_t out_size);
```

Copies the current clipboard text into `out` (always NUL-terminated) and
returns the number of payload bytes written. Truncates on a UTF-8 codepoint
boundary when the clipboard content exceeds `out_size - 1`. Returns `0` with
an empty string when the backend has no `clipboard_get` hook.

### `wlx_rect_contains`

```c
bool wlx_rect_contains(WLX_Rect r, float px, float py);
```

Returns `true` if point `(px, py)` is inside rect `r`. Float-precision; the
canonical point-in-rect query (internal hit tests route through it).

---

## Utility Functions

### `wlx_rect`

```c
WLX_Rect wlx_rect(float x, float y, float w, float h);
```

Construct a `WLX_Rect`.

### `wlx_rect_divide`

```c
void wlx_rect_divide(WLX_Rect r, WLX_Orient orient, size_t count,
                     const WLX_Slot_Size *sizes, float gap, WLX_Rect *out);
```

Divides `r` into `count` rects along `orient`, as a layout of the same
slots divides its own rect, into the caller's `out` (`count` entries).
`PX`, `PERCENT`, `FLEX` and min / max resolve as in a layout, with `gap`
between slots (negative reads as 0). `CONTENT` and `FILL` resolve as
`FLEX(1)`, since there is no content to measure and no viewport.
`sizes == NULL` divides equally. Boundaries and gaps are whole units, as a
layout's are at content scale 1. It takes no context and no frame buffer,
so it can be called at any time. Above `WLX_OFFSET_STACK_LIMIT` (64)
sized slots it takes one heap buffer, freed before it returns; equal
division never allocates.

### `wlx_rect_intersect`

```c
WLX_Rect wlx_rect_intersect(WLX_Rect a, WLX_Rect b);
```

Return the intersection of two rects. Result may have zero or negative
dimensions if they don't overlap.

### `wlx_align_rect`

```c
WLX_Rect wlx_align_rect(WLX_Rect parent_rect, float width, float height, WLX_Align align);
```

Compute a sub-rect of `parent_rect` positioned according to `align`. Used
internally for `slot_align`.

### `wlx_color_is_zero`

```c
static inline bool wlx_color_is_zero(WLX_Color c);
```

Returns `true` if all four color components are zero (the sentinel meaning
"use theme default").

### `wlx_parent_rect`

```c
WLX_Rect wlx_parent_rect(WLX_Context *ctx);
```

Return the full rect of the innermost layout on the stack. If no layout is
active, returns the root rect (`ctx->rect`). Does **not** advance the layout
cursor — this is a non-consuming peek.

Use this to size a child relative to its container without hardcoding pixel
values:

```c
float h = wlx_parent_rect(ctx).h;
wlx_layout_begin(ctx, 1, WLX_VERT,
    .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(h) });
```

### `wlx_scroll_panel_viewport`

```c
WLX_Rect wlx_scroll_panel_viewport(WLX_Context *ctx);
```

Return the viewport rect of the innermost scroll panel of the current layer.
Returns `{0}` if no scroll panel is active there: inside an overlay, a panel
of the base layer the overlay floats over does not count. Useful for sizing
children to the visible area rather than the (potentially larger) scrollable
content area.

### `wlx_scroll_panel_offset`

```c
float wlx_scroll_panel_offset(WLX_Context *ctx);
```

Return the current vertical scroll offset (units) of the innermost scroll
panel of the current layer, or `0` when none is active there. Pairs with
`wlx_scroll_panel_viewport`
to compute which rows of a long list are on screen; the list clipper uses both
internally.

### `wlx_last_rect`

```c
WLX_Rect wlx_last_rect(WLX_Context *ctx);
```

Return the rect of the most recent widget placed this frame (any widget on
the standard prologue: button, label, checkbox, dropdown face, ...). The
natural `wlx_tooltip_for` anchor right after a widget call:

```c
wlx_button(ctx, "Save");
wlx_tooltip_for(ctx, wlx_last_rect(ctx), "Write the file to disk");
```

Returns `{0}` before the first widget of a frame. A dropdown reports its
face even while its list is open (the rows are internal); inside an open
menu body the query reports the latest item, and after the block's
`wlx_menu_end` a `wlx_menu_button_begin` menu reports its face again (a
point-anchored `wlx_menu_begin` has no face and leaves the last rect as
the final item).

### `wlx_set_cull_offscreen`

```c
void wlx_set_cull_offscreen(WLX_Context *ctx, bool enabled);
```

Opt-in, default off. When enabled, the deferred recorder skips rect-bounded draw
commands (`RECT`, `RECT_LINES`, `RECT_ROUNDED`, `RECT_ROUNDED_LINES`,
`GRADIENT_V`, `TEXTURE`) whose rect lies fully outside the active clip, trimming
command-buffer size and backend replay for over-drawn lists and panels. Output
is unchanged because only provably-invisible commands are dropped. Text, shadow,
glow, line, circle, and ring are never culled (they extend outside, or are not
bounded by, a single rect).

### `wlx_measure_text_slice`

```c
void wlx_measure_text_slice(WLX_Context *ctx,
    const char *text, size_t len,
    WLX_Text_Style style, float *out_w, float *out_h);
```

Measure an explicit byte span. This is the canonical public text-measure entry
for callers that already know the byte length. `NULL` text is normalized to an
empty span. Wollix measures through `WLX_Backend.measure_text`, after the
style transform; either output pointer may be `NULL` (the backend still
receives both, as locals).

### `wlx_draw_text_slice`

```c
void wlx_draw_text_slice(WLX_Context *ctx,
    const char *text, size_t len,
    float x, float y, WLX_Text_Style style);
```

Draw an explicit byte span. The command buffer records only the span bytes
plus `text_len`; scratch storage is not NUL-terminated, and the replay in
`wlx_end` passes the span to `WLX_Backend.draw_text`.

### `wlx_measure_text`

```c
void wlx_measure_text(WLX_Context *ctx,
    const char *text, WLX_Text_Style style,
    float *out_w, float *out_h);
```

Convenience shim for NUL-terminated C strings. `NULL` is normalized to `""`.
The helper computes `strlen(text)` once and forwards to
`wlx_measure_text_slice()`.

### `wlx_draw_text`

```c
void wlx_draw_text(WLX_Context *ctx,
    const char *text, float x, float y, WLX_Text_Style style);
```

Convenience shim for NUL-terminated C strings. `NULL` is normalized to `""`.
The helper computes `strlen(text)` once and forwards to
`wlx_draw_text_slice()`.

### `wlx_draw_text_in`

```c
void wlx_draw_text_in(WLX_Context *ctx, WLX_Rect rect, const char *text,
    WLX_Text_Style style, WLX_Align align, WLX_Text_Overflow overflow);
```

Draw one line of text inside `rect`, placed by `align` as a label's text is. A line break
ends it. Where it does not fit, `overflow` says whether it is just cut or ends in
[`WLX_TEXT_ELLIPSIS`](#wlx_text_overflow); the mark also stands where a line break hides
more text. The text and the mark are aligned as one. Where the mark itself does not fit,
the text is cut without it.

The style is taken as it is, as by `wlx_draw_text`: the font size, the colour and the
opacity are the caller's. An empty `rect` or text draws nothing. A cut text costs no more
to measure when it is longer.

[Text in a box of your own](WIDGETS.md#text-in-a-box-of-your-own) has an example.

---

## Drawing Functions

Shapes, lines and textures between your widgets, drawn as the widgets draw theirs.
Call them between `wlx_begin` and `wlx_end`. What they draw takes its place in the
frame's order, under the clip of the panels around it and on the overlay it is
called in.

The arguments are taken as they are:

- No theme colour stands in for a `{0}` colour, which is invisible.
- The opacity is the caller's: scale the colour's alpha by
  [`wlx_opacity`](#wlx_push_opacity--wlx_pop_opacity--wlx_opacity).
- A box whose width or height is below 0 draws nothing. One of 0 is an empty box, and
  an outline round it draws nothing either.

One rule holds for the thickness of an outline or a line. Below 1 it is drawn 1 unit
thick with its alpha scaled (0.5 → 1 at half the alpha); at 0 or less nothing shows.

[Shapes in a slot of your own](WIDGETS.md#shapes-in-a-slot-of-your-own) has an example.

### `wlx_draw_rect`

```c
void wlx_draw_rect(WLX_Context *ctx, WLX_Rect rect, WLX_Color color);
```

Fill a rect.

### `wlx_draw_rect_lines`

```c
void wlx_draw_rect_lines(WLX_Context *ctx, WLX_Rect rect, float thick, WLX_Color color);
```

Outline a rect. The outline lies inside it, and fills it when `thick` is at least half
its shorter side.

### `wlx_draw_rect_rounded`

```c
void wlx_draw_rect_rounded(WLX_Context *ctx, WLX_Rect rect, float roundness,
    int segments, WLX_Color color);
```

Fill a rect with rounded corners. `roundness`, 0 to 1, is the corner's radius as a
fraction of half the shorter side: a square box at 1 is a circle, and below 0 is a
square corner. `segments` is how finely a corner is drawn on a backend that builds it
from triangles; 0 leaves it to the backend, as the themes do
(`theme->rounded_segments`). A circle is drawn with at least 16.

### `wlx_draw_rect_rounded_lines`

```c
void wlx_draw_rect_rounded_lines(WLX_Context *ctx, WLX_Rect rect, float roundness,
    int segments, float thick, WLX_Color color);
```

Outline a rect with rounded corners, inside it like `wlx_draw_rect_lines`. A square box
at `roundness` 1 gives a ring.

### `wlx_draw_line`

```c
void wlx_draw_line(WLX_Context *ctx, float x1, float y1, float x2, float y2,
    float thick, WLX_Color color);
```

Draw a line from one point to the other, half of `thick` on each side of it. A level
line 1 thick covers one row of pixels when its `y` ends in `.5`.

### `wlx_draw_texture`

```c
void wlx_draw_texture(WLX_Context *ctx, WLX_Texture texture, WLX_Rect src, WLX_Rect dst,
    WLX_Color tint);
```

Draw the `src` part of a texture, in its pixels, stretched over `dst`. `WLX_WHITE`
leaves the colours alone; any other tint multiplies them. A texture that is not loaded
(a `width` or `height` of 0) draws nothing, and so does an empty `src`. To fit or crop a
picture to its box, use [`wlx_image`](WIDGETS.md#wlx_image).

A negative `src.h` turns the picture upside down, as a
[render texture](WIDGETS.md#a-render-texture) needs. `src.y` stays the top edge of the
part to draw:

```c
wlx_draw_texture(ctx, texture,
    (WLX_Rect){ 0, 0, (float)texture.width, -(float)texture.height }, box, WLX_WHITE);
```

---

## Deferred Effect Commands

The glow/shadow widget and container fields (see
[WIDGETS.md § Glow and shadow fields](WIDGETS.md)) and the gradient fill fields
(see [WIDGETS.md § Gradient fill fields](WIDGETS.md)) are emitted through deferred
draw commands recorded into the command buffer before the element fill (the
gradient *replaces* the fill). The chrome path records them automatically; the
recorders below are also public so demos and custom widgets can emit an effect
directly.

| Command type | Recorder | Payload |
|--------------|----------|---------|
| `WLX_CMD_SHADOW` | `wlx_cmd_record_shadow` | `rect`, `color`, `offset_x`, `offset_y`, `blur`, `layers`, `roundness`, `rounded_segs` |
| `WLX_CMD_GLOW` | `wlx_cmd_record_glow` | `rect`, `color`, `spread`, `rings`, `roundness`, `rounded_segs` |
| `WLX_CMD_GRADIENT_V` | `wlx_cmd_record_gradient_v` | `rect`, `top`, `bottom`, `roundness`, `rounded_segs` |

These enum entries sit immediately before `WLX_CMD_TYPE_COUNT`, so the `WLX_CMD_*`
PERF histogram and any exhaustive `switch (cmd->type)` grow accordingly. At
replay each calls its optional backend callback (`draw_shadow` / `draw_glow` /
`draw_gradient_v`) when set, else runs a software fallback immediately.

### `wlx_cmd_record_shadow`

```c
void wlx_cmd_record_shadow(WLX_Context *ctx, WLX_Rect rect,
    WLX_Color color, float offset_x, float offset_y, float blur,
    int layers, float roundness, int rounded_segs);
```

Record a deferred soft drop shadow. `color` must already carry effective
opacity. At replay the dispatcher calls `WLX_Backend.draw_shadow` when set, else
the software fallback (layered offset rounded rects).

### `wlx_cmd_record_glow`

```c
void wlx_cmd_record_glow(WLX_Context *ctx, WLX_Rect rect,
    WLX_Color color, float spread, int rings,
    float roundness, int rounded_segs);
```

Record a deferred outer glow. `color` must already carry effective opacity. At
replay the dispatcher calls `WLX_Backend.draw_glow` when set, else the software
fallback (concentric expanding rounded outline rings).

### `wlx_cmd_record_gradient_v`

```c
void wlx_cmd_record_gradient_v(WLX_Context *ctx, WLX_Rect rect,
    WLX_Color top, WLX_Color bottom, float roundness, int rounded_segs);
```

Record a deferred vertical two-stop gradient fill. `top` / `bottom` must already
carry effective opacity. At replay the dispatcher calls
`WLX_Backend.draw_gradient_v` when set, else the software fallback slices the rect
into `max(1, rect.h / 4)` solid bands interpolating the two stops (each band
`rect.h / bands + 1` px tall, the `+1` guarding sub-pixel seams). Driven by the
`gradient_top` / `gradient_bottom` decoration fields; see
[WIDGETS.md § Gradient fill fields](WIDGETS.md).

---

## Widget Return Semantics

| Widget | Returns | Meaning |
|---|---|---|
| `wlx_button` | `bool` | **clicked** — press completed (or keyboard-activated) this frame |
| `wlx_checkbox` | `bool` | **changed** — a click flipped `*checked` this frame |
| `wlx_toggle` | `bool` | **changed** — a click flipped `*value` this frame |
| `wlx_radio` | `bool` | **changed** — a click selected this option this frame; a click on the option already selected returns `false` |
| `wlx_slider` | `bool` | **changed** — the value moved this frame (drag or keyboard) |
| `wlx_stepper`, `wlx_stepper_int` | `bool` | **changed** — a step changed the value this frame, or it lay outside the range and was put inside |
| `wlx_inputbox` | `bool` | **changed** — the buffer text was mutated this frame (typed or deleted). Focus is reported through the `.out_focused` out-param |
| `wlx_editor` | `bool` | **changed** — the document was mutated this frame (`*length` already updated); focus is reported through the `.out_focused` out-param |
| `wlx_label`, `wlx_image`, `wlx_separator`, `wlx_progress`, `wlx_widget` | `void` | No interaction result; decoration / display only |

To react to slider commits, combine the `changed` result with mouse-release
state from `WLX_Input_State`. Before v0.6, `wlx_inputbox` returned *focused*;
migrate by passing `.out_focused = &flag`.

---

## Widget — `wlx_widget`

```c
#define wlx_widget(ctx, ...options)
// void — no return value
```

Low-level colored rectangle. No text, no interaction beyond hover. Use for
dividers, spacers, or color swatches.

**Option struct:** `WLX_Widget_Opt`

```c
wlx_widget(ctx,
    .slot_align = WLX_CENTER, .width = 100, .height = 4,
    .back_color = (WLX_Color){ 80, 80, 80, 255 }
);
```

The fill field is `back_color`, as on every other widget.

## `wlx_slot_rect`

```c
#define wlx_slot_rect(ctx, ...options)
// WLX_Rect wlx_slot_rect_impl(WLX_Context *ctx, WLX_Slot_Rect_Opt opt, const char *file, int line);
```

Takes the next slot as a widget takes it and returns its rect, drawing
nothing: for drawing or hit-testing an application does itself in a slot.
The slot placement fields apply (`pos`, `span`, `padding` and the per-side
paddings), and a size is reported to the parent layout. A set `width` or
`height` places a sized rect inside the slot, as a widget's is placed. In a
`WLX_SLOT_CONTENT` slot the call reports only the size it is given: a set
height sizes the slot, and an unset one reports nothing, so the slot falls
to the floor of a CONTENT slot with nothing measured (1 px, or its min).
`wlx_widget` with no height would offer last frame's cell instead.

**Option struct:** `WLX_Slot_Rect_Opt`, the placement fields plus:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `width` | `float` | `WLX_UNSET` | Width of the rect inside the slot. Unset = the slot's width; in a HORZ CONTENT slot, unset reports no width |
| `height` | `float` | `WLX_UNSET` | Height of the rect inside the slot. Unset = the slot's height; in a VERT CONTENT slot, unset reports no height |

---

## Widget — `wlx_label`

```c
#define wlx_label(ctx, text, ...options)
// void — no return value
```

Static text label. Non-interactive regardless of content mode. Renders text
fitted within its slot rect; optional filled background when
`show_background = true` (which is the only place hover-brightness is
applied).

The same call supports text-only and text + image content modes through
`WLX_Label_Opt` — there is no separate `wlx_image_label` or `wlx_label_image`
function. Image-only is supported as an edge case; for pure image content
prefer [`wlx_image`](#widget--wlx_image). Mode is selected by the inputs:

- `text` non-empty, no `texture` → text-only.
- both valid → text + image.
- `texture` valid, `text` is `""` → image-only (edge case).

**Option struct:** `WLX_Label_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *sizing* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *typography* | | | `font`, `font_size`, `content_align`, `wrap` (default `true`) |
| `text_overflow` | `WLX_Text_Overflow` | `WLX_TEXT_OVERFLOW_CUT` | Whether a text that does not fit ends in `...`. See [Text that does not fit](WIDGETS.md#text-that-does-not-fit-wlx_text_overflow_fields) |
| *colors* | | | `front_color`, `back_color` |
| *border* | | | `border_color`, `border_width`, `roundness`, `rounded_segments` |
| `show_background` | `bool` | `false` | Draw filled background behind content. Hover brightens the fill only when this is `true`. |
| `texture` | `WLX_Texture` | zero handle | Optional image content. `width/height <= 0` means no image. |
| `texture_src` | `WLX_Rect` | `{0}` | Source sub-rect. `w/h <= 0` means the full texture. |
| `texture_flip_y` | `bool` | `false` | Show the image upside down, as [`wlx_image`'s `.flip_y`](WIDGETS.md#a-render-texture) does |
| `texture_scale` | `WLX_Image_Scale` | `WLX_IMAGE_SCALE_FIT` | How the texture fits its image rect. |
| `texture_tint` | `WLX_Color` | `{0}` | Tint applied to the texture. `{0}` resolves to `WLX_WHITE`; alpha multiplied by the opacity stack. |
| `image_placement` | `WLX_Image_Placement` | `WLX_IMAGE_PLACEMENT_LEFT` | Image position relative to text in text + image mode. |
| `image_size` | `float` | `0` | Reserved square size. `<= 0` derives from `font_size` (text + image) or uses the full label rect (image-only). |
| `image_text_gap` | `float` | `WLX_UNSET` | Pixels between image and text. `< 0` resolves to `font_size * 0.5`. |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around content (text + image). Unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side content inset. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side content inset. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side content inset. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side content inset. `< 0` falls back to `content_padding`. |
| `style` | `WLX_Text_Style` | `{0}` | Optional aggregate typography (`font`, `font_size`, `color`, `spacing`). When `style.font_size > 0` the aggregate replaces the individual `font`, `font_size`, `spacing`, and `front_color` before anything else resolves, so it sizes the label as those fields do (minimum height, CONTENT rows, the image gap), and its colour takes the label's opacity. A fully-zero `style.color` leaves `front_color` as it is. Setting both `style.font_size > 0` and the field `font_size > 0` is misuse: `style` wins, and `WLX_DEBUG` builds emit a once-per-site warning. |
| `vertical_metric` | `WLX_Vertical_Metric` | `WLX_VMETRIC_LINE_HEIGHT` | Vertical centering basis. `WLX_VMETRIC_LINE_HEIGHT` centers using the backend's reported line height. `WLX_VMETRIC_FONT_SIZE` centers using the font size (em box), giving consistent cap-height placement across backends whose line heights differ from the font size. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

Wrapped fitted labels break at word boundaries — after the last space or tab
that fits the row, inside a word only when it is wider than the row, with
overflowing whitespace hanging on its row and left out of the row's alignment
width — honor explicit `\n`, `\r\n`, and `\r` separators, and emit one backend
text draw per visible line. Labels are non-interactive: hover modulates only the optional
background, never the texture tint, and labels never consume clicks from
other widgets.

`content_align` positions the combined image+text block inside the label rect (or
the image-only sub-rect when `image_size > 0`); `image_placement` controls
which side of the text the image sits on. The two are independent.

See also: [`wlx_button`](#widget--wlx_button) for the parallel image-capable
button surface, [`WLX_Image_Scale`](#wlx_image_scale),
[`WLX_Image_Placement`](#wlx_image_placement).

---

## Widget — `wlx_image`

```c
#define wlx_image(ctx, texture, ...options)
// void — no return value
```

Draws an application-supplied `WLX_Texture` inside the widget rect.
Non-interactive: it takes no input and returns nothing. The texture must
have `width > 0` and `height > 0`. An unloaded texture is reported
through the error surface (`WLX_ERR_BAD_ARGUMENT`); it draws nothing,
and the widget still takes its slot. Under a `WLX_SIZE_CONTENT` width the
widget's intrinsic width is `src.w`, or the texture's width when
`src.w <= 0`.

**Option struct:** `WLX_Image_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *sizing* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| `scale` | `WLX_Image_Scale` | `WLX_IMAGE_SCALE_STRETCH` | How the texture fits the widget rect; see [`WLX_Image_Scale`](#wlx_image_scale). |
| `content_align` | `WLX_Align` | `WLX_CENTER` | Positions the image inside the widget rect under `FIT` and `NONE`, and anchors the crop under `FILL`; no effect under `STRETCH`. |
| `tint` | `WLX_Color` | `{0}` | Tint applied to the texture. `{0}` resolves to `WLX_WHITE`; alpha multiplied by the opacity stack. |
| `src` | `WLX_Rect` | `{0}` | Source sub-rect. `w` or `h <= 0` means the full texture. |
| `flip_y` | `bool` | `false` | Show the picture upside down, for a [render texture](WIDGETS.md#a-render-texture) stored bottom up. The crop and `content_align` go by the picture as seen, `src` by the rows as stored |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

The image has no border, background or content padding; `slot_align`
places the widget rect in its slot and `content_align` places the image
inside that rect.

```c
wlx_image(ctx, spritesheet,
    .scale = WLX_IMAGE_SCALE_NONE,
    .content_align = WLX_TOP_LEFT,
    .src = (WLX_Rect){ 0, 0, 32, 32 });
```

See also: [`WLX_Image_Scale`](#wlx_image_scale), the image-capable
[`wlx_label`](#widget--wlx_label) and [`wlx_button`](#widget--wlx_button),
and the [`wlx_image` guide](WIDGETS.md#wlx_image).

---

## Widget — `wlx_button`

```c
#define wlx_button(ctx, text, ...options)
// Returns: bool — true on click
```

Clickable button. Always draws a filled `back_color` rectangle; hover
brightens it automatically (override with `hover_brightness` or
`hover_back_color`). Returns `true` on the frame the click completes
(press then release while hovering) or on keyboard activation (Space/Enter
while the button has the focus ring, or is hovered and no ring shows).

The same call supports text-only, image-only, and image+text content modes
through `WLX_Button_Opt` — there is no separate `wlx_image_button` function.
Mode is selected by the inputs:

- `text` non-empty, no `texture` → text-only.
- `texture` valid, `text` is `""` → image-only.
- both valid → image+text.

**Option struct:** `WLX_Button_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *shared fields* | | | placement, sizing, state, typography (default `wrap = true`), `text_overflow`, colors, border |
| `hover_brightness` | `float` | `WLX_UNSET` | Per-call hover brightness shift for the fill. Unset uses `theme->hover_brightness`; a negative value darkens (e.g. for an already-bright accent fill). |
| `hover_back_color` | `WLX_Color` | `{0}` | Per-call hover fill replacement. When set, replaces `back_color` while hovered instead of using the brightness path. `{0}` = unset. |
| `texture` | `WLX_Texture` | zero handle | Optional image content. `width/height <= 0` means no image. |
| `texture_src` | `WLX_Rect` | `{0}` | Source sub-rect. `w/h <= 0` means the full texture. |
| `texture_flip_y` | `bool` | `false` | Show the image upside down, as [`wlx_image`'s `.flip_y`](WIDGETS.md#a-render-texture) does |
| `texture_scale` | `WLX_Image_Scale` | `WLX_IMAGE_SCALE_FIT` | How the texture fits its image rect. |
| `texture_tint` | `WLX_Color` | `{0}` | Tint applied to the texture. `{0}` resolves to `WLX_WHITE`; alpha multiplied by the opacity stack. |
| `image_placement` | `WLX_Image_Placement` | `WLX_IMAGE_PLACEMENT_LEFT` | Image position relative to text in image+text mode. |
| `image_size` | `float` | `0` | Reserved square size. `<= 0` derives from `font_size` (image+text) or uses the full button rect (image-only). |
| `image_text_gap` | `float` | `WLX_UNSET` | Pixels between image and text. `< 0` resolves to `font_size * 0.5`. |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around content (text + image). Chrome and hit rect stay at the full button rect. unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side content inset. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side content inset. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side content inset. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side content inset. `< 0` falls back to `content_padding`. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site. |

Button captions follow the same fitted line/run layout and per-line alignment
behavior as labels. Hover modulates only the chrome background — the texture
tint is not double-modulated by hover.

`content_align` positions the combined image+text block inside the button rect (or
the image-only sub-rect when `image_size > 0`); `image_placement` controls
which side of the text the image sits on. The two are independent.

See also: [`wlx_label`](#widget--wlx_label) for the parallel non-interactive
label surface, [`WLX_Image_Scale`](#wlx_image_scale),
[`WLX_Image_Placement`](#wlx_image_placement).

---

## Widget — `wlx_checkbox`

```c
#define wlx_checkbox(ctx, text, checked, ...options)
// Returns: bool — true when toggled
```

| Parameter | Type | Description |
|-----------|------|-------------|
| `text` | `const char *` | Label text |
| `checked` | `bool *` | Pointer to state — toggled on click |

Supports native and texture-backed rendering. Texture mode activates only
when **both** `tex_checked` and `tex_unchecked` are drawable; otherwise both
states fall back to native rendering. The texture path follows the same
source-rect and tint contract as `wlx_label`, `wlx_button`, and `wlx_image`:
an unset source rect uses the full texture, an unset tint resolves to
`WLX_WHITE`, both tints participate in opacity resolution, and hover
brightness does not modulate texture tint. `check_color` only affects native
rendering. Use `wlx_checkbox(..., .tex_checked = ..., .tex_unchecked = ...)`
instead of the removed `wlx_checkbox_tex` compatibility macro.

The glyph is font-sized; in a content rect shorter than the font it shrinks
to 0.8 of the content height. With `.wrap`, the label wraps into the full
content height below the glyph row's top edge.

**Option struct:** `WLX_Checkbox_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *shared fields* | | | placement, sizing, state, typography (default `wrap = false`), `text_overflow`, colors |
| `full_slot_hit` | `bool` | `true` | Use the full slot rect for hover/click interaction |
| `border_color` | `WLX_Color` | `{0}` | Indicator border. `{0}` = theme `checkbox.border` |
| `border_width` | `float` | `WLX_UNSET` | Indicator border width. unset = theme `checkbox.border_width` |
| `roundness` | `float` | `WLX_UNSET` | Indicator corner roundness. unset = theme default |
| `rounded_segments` | `int` | `WLX_UNSET` | Rounded-corner segment count. unset = theme default |
| `check_color` | `WLX_Color` | `{0}` | Checkmark color (native mode only). `{0}` = theme `checkbox.check` |
| `hover_brightness` | `float` | `WLX_UNSET` | Hover brightness shift of the indicator. Uses `theme->hover_brightness` when unset |
| `tex_checked` | `WLX_Texture` | zero handle | Checked-state texture; both `tex_checked` and `tex_unchecked` must be drawable to activate texture mode |
| `tex_unchecked` | `WLX_Texture` | zero handle | Unchecked-state texture; required alongside `tex_checked` for texture mode |
| `tex_checked_src` | `WLX_Rect` | `{0}` | Source rect within `tex_checked`. `{0}` (or `w <= 0 \|\| h <= 0`) = full texture |
| `tex_unchecked_src` | `WLX_Rect` | `{0}` | Source rect within `tex_unchecked`. `{0}` = full texture |
| `tex_checked_tint` | `WLX_Color` | `{0}` | Tint applied to `tex_checked`. `{0}` = `WLX_WHITE` |
| `tex_unchecked_tint` | `WLX_Color` | `{0}` | Tint applied to `tex_unchecked`. `{0}` = `WLX_WHITE` |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around the indicator + label content. Chrome and slot stay put; the hit rect honours `full_slot_hit`. unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side override. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side override. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side override. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side override. `< 0` falls back to `content_padding`. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

---

## Widget — `wlx_inputbox`

```c
#define wlx_inputbox(ctx, label, buffer, buffer_size, ...options)
// Returns: bool — true when the buffer text changed this frame (focus is
// reported through .out_focused)

#define wlx_textarea(ctx, label, buffer, buffer_size, ...options)
// Sugar: wlx_inputbox with .multiline = true, .wrap = true, .label_wrap = true,
// .content_align = WLX_TOP_LEFT preset before the caller's options (each
// preset overridable per call)
```

UTF-8 text input. Click to focus, type to edit, Enter/Escape/click-away to
unfocus. With `.multiline = true` Enter instead inserts a newline and keeps
focus (Escape or click-away leaves), UP/DOWN move the caret by visual line
with a sticky column, and content taller than the field scrolls internally:
caret-follow keeps the caret line visible on every caret move or edit, the
wheel scrolls the overflowing field under the pointer (consuming the event before any
enclosing scroll panel), a draggable scrollbar appears while overflowing
(`.show_scrollbar`), and drag-selecting past the band edge auto-scrolls.
The buffer stays one byte buffer, but when `wrap` is enabled the visible
text and cursor are laid out over fitted visual lines using the same
line/run measurement path as labels and buttons, with one difference for
edited text: a space or tab that does not fit the row never hangs past the
field - the row breaks at the previous whitespace (the word before it moves
down) or the whitespace opens the next row - so the caret always stays
inside the field. Multiline geometry runs on
its own budget (`WLX_INPUTBOX_MULTILINE_MAX_UNITS` 4096 /
`WLX_INPUTBOX_MULTILINE_MAX_LINES` 512, compile-time overridable); past it
the caret pins to the last built line while the buffer keeps accepting
text.

Editing model (all mutations and offsets are grapheme-cluster safe: the
text unit is an approximated extended grapheme cluster — combining marks,
ZWJ sequences, variation selectors and regional-indicator pairs join — so
no caret, selection edge, delete or truncation ever lands inside one):

- **Deletion** — BACKSPACE deletes the cluster before the caret, DELETE
  the one at it; both repeat while held (OS auto-repeat via
  `keys_repeated`).
- **Navigation** — LEFT/RIGHT move by cluster (repeat while held);
  Ctrl/Alt+LEFT/RIGHT move by word; HOME/END jump within the caret's visual
  line; command+HOME/END jump to the buffer start/end. In multiline mode
  UP/DOWN move to the adjacent visual line (hard and soft breaks alike) at a
  sticky column that survives shorter lines until a horizontal caret change;
  UP on the first line clamps to the line start, DOWN on the last line to the
  line end.
- **Selection** — SHIFT with any caret motion extends from the anchor; a
  plain motion collapses. Click places the caret, drag extends, double-click
  selects the word, triple-click selects all; SHIFT+click extends. The
  highlight uses `selection_color`. Typing, paste, BACKSPACE, and DELETE
  replace a live selection.
- **Clipboard** — command+C copy, command+X cut, command+V paste, command+A
  select all, where the command modifier is Cmd on Apple platforms, in a browser
  there as well, and Ctrl elsewhere (`wlx_mod_command_down`). Paste is not
  limited by the per-frame `text_input` stream (`WLX_INPUT_TEXT_BYTES`) and truncates to `buffer_size` on a cluster boundary
  (a partial cluster never lands).
  On the bare-WASM backend the clipboard is a best-effort cached string:
  copy/cut update the browser clipboard asynchronously, and cross-app content
  arrives only after a browser paste gesture refreshes the cache.
- **Undo/redo** — command+Z undoes and command+Shift+Z or command+Y redoes,
  repeating while held. Typed, BACKSPACE and DELETE runs coalesce into one
  step; arrows, caret-moving clicks, Enter, paste, cut, word and selection
  deletes and an undo itself start a new one. Each step restores the bytes
  and the caret pair (selection included); a new edit clears redo;
  `read_only` rejects the chords and `password` fields keep no journal. The
  journal is bounded per widget by `WLX_TEXT_UNDO_ENTRIES` (512) and
  `WLX_TEXT_UNDO_BYTES` (256 KB), overridable pre-include (`0` entries
  compiles it out); history is dropped on an external length change or a
  `.revision` bump. See WIDGETS.md "Undo and redo".

| Parameter | Type | Description |
|-----------|------|-------------|
| `label` | `const char *` | Label drawn to the left. When the field is too narrow for it and three times `font_size` of input, it is clipped at the field box, or wraps into rows under `label_wrap` |
| `buffer` | `char *` | Writable text buffer |
| `buffer_size` | `size_t` | Total buffer size (must be ≥ 2) |

**Option struct:** `WLX_Inputbox_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *shared fields* | | | placement, sizing, state, typography, colors. `wrap` (default `false`) wraps the body of a multiline field into field-wide rows; a single-line or password field ignores it |
| `label_wrap` | `bool` | `false` | A label too wide for the field wraps into rows over the field's height instead of being clipped at the field box. Applies in any mode; a label that fits is unaffected |
| `content_padding` | `float` | `WLX_UNSET` (10) | Outer gutter inset applied to all sides. See `WLX_CONTENT_PADDING_FIELDS`. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side override. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side override. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side override. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side override. `< 0` falls back to `content_padding`. |
| `border_color` | `WLX_Color` | `{0}` | Unfocused border. `{0}` = theme `border` |
| `border_width` | `float` | `WLX_UNSET` | Border width. unset = theme `input.border_width`, then theme `border_width` |
| `roundness` | `float` | `WLX_UNSET` | Corner roundness. unset = theme default |
| `rounded_segments` | `int` | `WLX_UNSET` | Rounded-corner segment count. unset = theme default |
| `border_focus_color` | `WLX_Color` | `{0}` | Focused border. `{0}` = theme `input.border_focus` |
| `cursor_color` | `WLX_Color` | `{0}` | Blinking cursor. `{0}` = theme `input.cursor` |
| `selection_color` | `WLX_Color` | `{0}` | Selection highlight fill. `{0}` = theme `input.selection`, then translucent accent |
| `password` | `bool` | `false` | Masked field: renders one `*` per grapheme cluster (one Backspace per `*`) while the buffer keeps the plaintext; forces `wrap = false` and suppresses copy/cut |
| `read_only` | `bool` | `false` | Rejects every mutation (typing, delete, cut, paste) while focus, selection, caret, and copy keep working. Distinct from `disabled`: no interaction lockout, no dimming |
| `multiline` | `bool` | `false` | Enter inserts a newline and keeps focus (Escape/click-away blurs); UP/DOWN move by visual line with a sticky column; overflow scrolls internally with caret-follow and wheel. Forced off by `password`; composes with `read_only` (insert rejected, focus kept) |
| `show_scrollbar` | `bool` | `true` | Draggable vertical scrollbar while multiline content overflows; `false` keeps wheel/caret-follow scrolling without the affordance. Inert outside multiline overflow |
| `revision` | `uint32_t` | `0` | External-mutation guard for the undo history; bump after out-of-widget buffer edits (a length change is detected on its own) |
| `texture` | `WLX_Texture` | zero handle | Optional icon drawn inside the field. `width <= 0` or `height <= 0` = no icon |
| `texture_src` | `WLX_Rect` | `{0}` | Icon source sub-rect. `w <= 0` or `h <= 0` = full texture |
| `texture_tint` | `WLX_Color` | `{0}` | Icon tint. `{0}` resolves to `WLX_WHITE` |
| `image_placement` | `WLX_Image_Placement` | `WLX_IMAGE_PLACEMENT_LEFT` | Interior edge for the icon. Only `LEFT`/`RIGHT` meaningful; `TOP`/`BOTTOM` treated as `LEFT` |
| `image_size` | `float` | `0` | Reserved square icon size. `<= 0` = auto from `font_size`, clamped to the field interior |
| `image_text_gap` | `float` | `WLX_UNSET` | Gap between the icon band and text. `< 0` = `font_size * 0.5` |
| `out_focused` | `bool *` | `NULL` | Receives whether the field takes typing. False after Enter or Escape, although the focus ring stays. `NULL` = not reported |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

`content_padding*` controls the outer gutter (label area, input rect
position, vertical centering). The text cursor inside the editing box is
additionally inset by the fixed internal constant `WLX_TEXT_FIELD_INSET`
(5 units) on the x-axis only; with the default `content_padding = 10` this equals the
pre-migration value of `content_padding / 2`.

`wrap` is off by default; `wlx_textarea` turns it on. In a multiline field
with `wrap`, long lines break into field-wide rows, and cursor placement
resolves from the same fitted line records used for rendering. Without it,
existing newline bytes still produce one visual line each.

A non-zero `texture` draws an icon inside the field on the leading (`LEFT`,
default) or trailing (`RIGHT`) interior edge, centered vertically independent of
`content_align`. The reserved band (`image_size + image_text_gap`) insets the text and
caret so they never overlap the icon; a zero `texture` keeps the field text-only
with unchanged geometry. The icon is texture-based, matching the image content of
`wlx_label` / `wlx_button` / `wlx_checkbox`.

---

## Widget — `wlx_editor`

```c
#include "wollix_editor.h"   // companion header: include after wollix.h

#define wlx_editor(ctx, label, buffer, buffer_cap, length, ...options)
// Returns: bool — true when the text changed this frame
```

The editor lives in the companion header `wollix_editor.h`, included
after `wollix.h` (and any backend adapter) in every translation unit
that uses it; exactly one TU defines `WOLLIX_IMPLEMENTATION` and
includes both, as with the core alone. It defines two compile-time knobs,
`WLX_EDITOR_OVERSCAN_LINES` and `WLX_EDITOR_WRAP_PIECE_BYTES`; the others
(`WLX_TEXT_LINE_MAX_UNITS`, `WLX_EDITOR_ORIGIN_BACKSCAN`) remain
defined by the core, as do the undo journal caps (`WLX_TEXT_UNDO_ENTRIES`,
`WLX_TEXT_UNDO_BYTES`). The editor's windowed-text model — line index,
retained geometry, windowed origin, wrapped rows — is documented in
[EDITOR_MODEL.md](EDITOR_MODEL.md).

Windowed text editor over a caller-owned flat buffer with an
explicit length in/out — non-wrapping by default, with an opt-in wrapped
mode (`.wrap`) that breaks hard lines into band-wide rows (`size_t *length` is authoritative in both
directions; the buffer need not be NUL-terminated, though the widget
maintains a trailing NUL opportunistically when `*length < buffer_cap`).
The contiguous caller-owned buffer is the permanent document contract:
the library never owns, copies or re-materialises the document,
and a library-managed document, if one is ever added, is a separate entry
point rather than a change to this signature.
Only the visible window of lines is measured, built, and drawn, so frame
cost is O(viewport) at any document size; geometry rests on a context-owned
per-widget line index (hard line start offsets) built by a single newline
scan on the first frame and whenever the guard fires (`*length` change,
`.revision` change, or a sampled hard-line-start probe), and patched from
the edit span after every widget edit: entries before the edit keep, the
dirty bytes are re-derived, entries after it shift by the delta, and the
result is identical to a rebuild (a test contract). A keystroke therefore
costs the buffer memmove (O(bytes after the caret)) plus the index shift
(O(lines after the caret)): on a 10 MB / 1,000,000-line document a
keystroke at offset 0 measures about 3.5 ms on the reference machine
(8 ms when it rescanned the document), mid-document edits proportionally
less, and idle frames run no O(document) work.
Bump `.revision` after mutating the buffer outside the widget.

Editing and navigation follow the `wlx_inputbox` vocabulary (typing, Enter,
Backspace/Delete with Ctrl/Alt word variants, command+C/X/V/A, command+Z
undo and command+Shift+Z / command+Y redo (the inputbox's journal
semantics, with Tab and Enter as steps of their own), arrows with
word motion, HOME/END, sticky-column UP/DOWN, SHIFT-extended selection,
click/double/triple/drag mouse model), plus editor-specific behavior: Tab
inserts a literal `\t` rendered with next-tab-stop expansion
(`.tab_columns`, default 4 space-advance columns), PageUp/PageDown move the
caret by one viewport, Ctrl/Cmd+Home/End jump to the document ends, and the
view scrolls on both axes (Shift+wheel scrolls horizontally; drag-select
auto-scrolls on both axes; caret-follow keeps the caret visible after every
caret change or edit). The vertical scrollbar thumb is exact from the line
count (never drawn shorter than 20px); the horizontal range approximates from the widest line seen so far
and stays open while a visible line remains width-truncated. An unwrapped
line longer than `WLX_TEXT_LINE_MAX_UNITS` (default 1024,
`#ifndef`-overridable) is measured from a place near the view, so the caret,
the view and edits reach every byte of it.

Under `.wrap`, vertical motion, hit-tests, and caret-follow work in visual
rows (row-relative sticky column; HOME/END go to the caret's visual row, as
in the textarea);
horizontal scrolling disappears and Shift+wheel is not consumed; the
vertical thumb becomes a documented approximation that maps hard lines,
with the track end always meaning the document end. A line of any length
shows whole: one longer than `WLX_EDITOR_WRAP_PIECE_BYTES` (default 3072,
`#ifndef`-overridable, larger than 128) is laid out in pieces of about that
length, and the last row of a piece can end early. Pieces stay inside the
editor: the gutter numbers the line once, and `.out_view` and the span
callbacks name the line of the document. Caret and selection are byte offsets
and survive runtime mode toggles.

| Parameter | Type | Description |
|-----------|------|-------------|
| `label` | `const char *` | Optional label drawn to the left (`NULL` = none); clipped at the editor box when the field is too narrow for it and three times `font_size` |
| `buffer` | `char *` | Writable document bytes (caller-owned) |
| `buffer_cap` | `size_t` | Buffer capacity; bounds every insert (UTF-8 boundary truncation) |
| `length` | `size_t *` | In/out authoritative document length |

**Option struct:** `WLX_Editor_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *shared fields* | | | placement, sizing, state, typography (text is top-left; `content_align` places the label), colors |
| `wrap` | `bool` | `false` | Wrapped mode: band-wide rows per hard line, row-based motion, approximate vertical thumb, no horizontal scroll |
| `content_padding` (+ per-side) | `float` | `WLX_UNSET` (10) | Outer inset; same model as `wlx_inputbox` |
| `border_color` / `border_width` / `roundness` / `rounded_segments` | | theme | Chrome, as on `wlx_inputbox` |
| `border_focus_color` | `WLX_Color` | `{0}` | Focused border. `{0}` = theme `input.border_focus` |
| `cursor_color` | `WLX_Color` | `{0}` | Caret. `{0}` = theme `input.cursor` |
| `selection_color` | `WLX_Color` | `{0}` | Selection fill. `{0}` = theme `input.selection`, then translucent accent |
| `span_color` / `span_color_user` | `WLX_Text_Span_Color_Fn` / `void *` | `NULL` | Per-span colour callback (syntax highlighting): asked at draw time for the visible records only, never retained; zero colour = `front_color`; span colours take the disabled shift and opacity. See "Per-span colour" in the text section |
| `span_back_color` / `span_back_color_user` | `WLX_Text_Span_Color_Fn` / `void *` | `NULL` | Per-span background callback (search hits): asked like `span_color` and independent of it, drawn under the selection and the text; a zero or fully transparent colour paints nothing. See "Per-span colour" in the text section |
| `out_focused` | `bool *` | `NULL` | Receives whether the editor takes typing. False after Escape, although the focus ring stays |
| `out_view` | `WLX_Editor_View *` | `NULL` | Receives the caret, the selection, the caret's line, the line count and the visible lines (below) |
| `request` | `WLX_Editor_Request *` | `NULL` | Asks the editor to set the selection or to bring a range into view; applied and zeroed by the call (below) |
| `read_only` | `bool` | `false` | Rejects mutations; focus, caret, selection, copy keep working |
| `show_scrollbar` | `bool` | `true` | Draggable scrollbars while overflowing (vertical exact unwrapped / approximate wrapped, horizontal approximate) |
| `line_numbers` | `bool` | `false` | Leading line-number gutter; gutter presses never touch caret, selection, or focus |
| `tab_columns` | `int` | `4` | Tab-stop width in space-advance columns |
| `revision` | `uint32_t` | `0` | External-mutation guard; bump after out-of-widget buffer edits (rebuilds the line index and drops the undo history) |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

### `WLX_Editor_View`

```c
typedef struct {
    size_t cursor;         // the caret: the selection's moving end
    size_t anchor;         // the selection's fixed end; equals cursor when empty
    size_t line;           // the caret's line
    size_t line_start;     // that line's first byte
    size_t line_count;     // lines in the document; 0 = the editor was not laid out
    size_t first_visible;  // the first and the last line with a part inside
    size_t last_visible;   // the text area
} WLX_Editor_View;
```

What `.out_view` receives. Every call writes the whole struct.

- **Offsets** are byte offsets into the buffer as the call returns it, this
  frame's edits included. They lie within `*length` and on a grapheme
  cluster boundary, and hold until the buffer next changes.
- **Lines** are hard lines, wrapped or not, counted from 0 (the gutter
  counts from 1). A document that ends in a newline has an empty last line.
- **`line_count`** is at least 1 once the editor laid out its text, so 0
  means it did not this frame (a NULL buffer, no room for text, or out of
  memory), and the other fields are 0 too.

There is no column: `cursor - line_start` is the byte column, and
[WIDGETS.md](WIDGETS.md#reading-the-caret-and-the-view) shows how to count
characters.

### `WLX_Editor_Request`

```c
typedef enum {
    WLX_EDITOR_REVEAL_NONE = 0,  // leave the view alone
    WLX_EDITOR_REVEAL_NEAREST,   // scroll the least distance that shows it whole
    WLX_EDITOR_REVEAL_CENTER,    // centre it; sideways, go back to the line's start
                                 // where that shows it too
} WLX_Editor_Reveal;

typedef struct {
    bool select;               // set the selection: cursor is the caret
    size_t anchor, cursor;
    WLX_Editor_Reveal reveal;  // bring [offset, offset_end) into view
    size_t offset;
    size_t offset_end;         // at or before offset (0, say): that one place
} WLX_Editor_Request;
```

What `.request` asks. The call applies it in that frame and zeroes it; a
zeroed request asks for nothing. Each editor needs its own: one shared by two
goes to whichever is called first.

- **The two halves are independent.** `select` never scrolls. `reveal` never
  moves the caret or the selection. "Go to" uses both. Neither needs or
  changes the focus, and both work in a read-only editor.
- **Offsets** refer to the buffer as it is passed to the call. One past the
  end reads as the end, and one inside a grapheme cluster as its start
  (`offset_end`: as its end).
- **Each axis is placed by itself.** A range that shows whole on an axis does
  not move the view there. One with more rows than the text area holds shows
  from its first row, and one wider than the text area from its start.
  Sideways, only the part on the first line of the range counts; wrapped
  text does not scroll sideways.
- **A jump takes one frame.** The range is in view in the frame that applies
  the request, and still is in the next one.
- **It scrolls the editor only,** not a scroll panel around it.
- **Beside this frame's input:** the selection applies before the keys, so
  typing in the same frame replaces it. The range moves with the frame's
  edits, as its text does; text inserted right at its end does not join it.
  The reveal wins the frame over the wheel and a held scrollbar thumb, and
  the thumb takes the view back on the next.
- **During a composition** the caret is the input method's, and `select` has
  no effect; on the frame that ends the composition it applies after the
  text has landed. `reveal` scrolls either way.
- **When it waits.** While the editor is not called, or is skipped, the
  request stays as it is. When the call cannot lay out its text (`line_count`
  is 0), `select` applies and `reveal` stays in the request, its offsets
  moved along with the frame's edits.

Usage is in [WIDGETS.md](WIDGETS.md#going-to-a-place).

---

## Widget — `wlx_slider`

```c
#define wlx_slider(ctx, label, value, ...options)
// Returns: bool — true when value changes
```

Horizontal slider. Click/drag the thumb or click the track to jump. A Tab
stop: while it holds the focus ring, Left/Down and Right/Up move it by
`.step`, PageDown/PageUp by ten steps, Home/End to the ends (held keys
repeat; never on hover).

| Parameter | Type | Description |
|-----------|------|-------------|
| `label` | `const char *` | Label to the left (can be `NULL`) |
| `value` | `float *` | Pointer to value. Outside `[min_value, max_value]` (NaN included) it is clamped and written back, and the call returns `true`; a reversed range is reported and the value takes `max_value` |

**Option struct:** `WLX_Slider_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | `pos`, `span`, `padding` |
| *sizing* | | | `overflow`, `slot_align`, `width`, `height`, min/max, `opacity` |
| *state* | | | `disabled`, `take_focus`, `out_focused`. See [`WLX_WIDGET_STATE_FIELDS`](#wlx_widget_state_fields--wlx_widget_state_defaults) |
| `font` | `WLX_Font` | `WLX_FONT_DEFAULT` | Font for label/value text |
| `font_size` | `int` | `0` | Font size |
| `content_align` | `WLX_Align` | `WLX_LEFT` | Label text alignment |
| `spacing` | `int` | `0` | Opt-in extra tracking for label/value text. `0` = natural backend spacing |
| `show_value` | `bool` | `true` | Show the numeric value readout to the right of the track, half the font size after it (the label text always shows) |
| `track_color` | `WLX_Color` | `{0}` | Track background. `{0}` = theme `slider.track` |
| `thumb_color` | `WLX_Color` | `{0}` | Thumb handle. `{0}` = theme `slider.thumb` |
| `label_color` | `WLX_Color` | `{0}` | Label text. `{0}` = theme `slider.label` |
| `track_height` | `float` | `0` | Track bar height. `0` = default (6) |
| `thumb_width` | `float` | `0` | Thumb handle width and default visual height. `0` = default (14) |
| `border_color` | `WLX_Color` | `{0}` | Border color. `{0}` = theme `border` |
| `border_width` | `float` | `WLX_UNSET` | Border width. unset = theme `border_width` |
| `roundness` | `float` | `WLX_UNSET` | Corner rounding. unset = theme default, or pill ends when the theme is sharp |
| `rounded_segments` | `int` | `WLX_UNSET` | Segments for rounded drawing. unset = theme default |
| `hover_brightness` | `float` | `WLX_UNSET` | Track hover brightness shift. Uses `theme->hover_brightness` when unset |
| `thumb_hover_brightness` | `float` | `WLX_UNSET` | Thumb hover brightness shift. Unset = half of `hover_brightness` |
| `fill_inactive_brightness` | `float` | `-0.3` | Filled-portion brightness offset |
| `min_value` | `float` | `0.0` | Minimum slider value |
| `max_value` | `float` | `1.0` | Maximum slider value |
| `step` | `float` | `0` | Key step while focused (arrows one, PageUp/PageDown ten). `<= 0` = `(max_value - min_value) / 100`; dragging stays continuous |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around the label / track / value region. Drag hit-rect tracks the inset track. unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side override. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side override. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side override. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side override. `< 0` falls back to `content_padding`. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

---

## Widget — `wlx_stepper`

```c
#define wlx_stepper(ctx, label, index, options, count, ...options)
#define wlx_stepper_int(ctx, label, value, ...options)
// Return: bool — true when the value changes
```

One value between two arrows: an entry of a list, or a whole number. A Tab stop:
while it holds the focus ring, Left/Right step (held keys repeat), Enter/Space step
forward and Home/End go to the ends. The mouse steps on the arrows. A step that would
pass an end stops on it; the next one goes around with `.wrap_around`, unless it is
the repeat of a held key.

| Parameter | Type | Description |
|-----------|------|-------------|
| `label` | `const char *` | Text at the left (can be `NULL`) |
| `index` | `int *` | The chosen entry. Outside the list it is put inside and written back, and the call returns `true` |
| `options` | `const char *const *` | The entries. A `NULL` entry shows as empty |
| `count` | `size_t` | How many there are. `0` draws the row disabled and leaves `*index` alone |
| `value` | `int *` | The number. Outside `[min_value, max_value]` it is put inside and written back, and the call returns `true`; a reversed range is reported and the value takes `max_value` |

**Option struct:** `WLX_Stepper_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | `pos`, `span`, `padding` |
| *sizing* | | | `overflow`, `slot_align`, `width`, `height`, min/max, `opacity` |
| *state* | | | `disabled`, `take_focus`, `out_focused`. See [`WLX_WIDGET_STATE_FIELDS`](#wlx_widget_state_fields--wlx_widget_state_defaults) |
| *typography* | | | `font`, `font_size`, `content_align` (the label's), `spacing` |
| `text_overflow` | `WLX_Text_Overflow` | `WLX_TEXT_OVERFLOW_CUT` | How a label or value that does not fit ends |
| *colours* | | | `front_color` (texts and arrows), `back_color` |
| *border* | | | See [`WLX_BORDER_FIELDS`](#wlx_border_fields--wlx_border_defaults) |
| `hover_brightness` | `float` | `WLX_UNSET` | Brightness shift of the row under the pointer. Uses `theme->hover_brightness` when unset |
| `hover_back_color` | `WLX_Color` | `{0}` | Fill under the pointer instead of the shift |
| *content padding* | | | See [`WLX_CONTENT_PADDING_FIELDS`](#wlx_content_padding_fields--wlx_content_padding_defaults) |
| `value_width` | `float` | `0` | Width of the value with its two arrows. `<= 0` = half of the row, or all of it without a label |
| `wrap_around` | `bool` | on for `wlx_stepper`, off for `wlx_stepper_int` | A step from the last value goes to the first, and back; a held key stops at the end |
| `min_value` | `int` | `0` | Lowest value (`wlx_stepper_int` only, as the next two) |
| `max_value` | `int` | `100` | Highest value |
| `step` | `int` | `1` | What one step adds. Below 1 it is reported and counts as 1 |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

Each has its own defaults: `wlx_default_stepper_opt` / `wlx_stepper_opt_defaults()` and
`wlx_default_stepper_int_opt` / `wlx_stepper_int_opt_defaults()`. They differ in
`.wrap_around` alone. See [Widgets - `wlx_stepper`](WIDGETS.md#wlx_stepper) for an
example.

---

## Widget — `wlx_separator`

```c
#define wlx_separator(ctx, ...options)
// void — no return value
```

Non-interactive divider. Draws a horizontal line when the resolved widget rect
is wider than tall, and a vertical line when it is taller than wide.

**Option struct:** `WLX_Separator_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *sizing* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| `back_color` | `WLX_Color` | `{0}` | Divider color. `{0}` = theme `border` |
| `thickness` | `float` | `1.0` | Divider thickness in units. Below 1 it is drawn 1 unit thick and fainter to match |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

---

## Widget — `wlx_progress`

```c
#define wlx_progress(ctx, value, ...options)
// void — no return value
```

Non-interactive progress bar. `value` is clamped to the range `[0.0, 1.0]`
before drawing.

| Parameter | Type | Description |
|-----------|------|-------------|
| `value` | `float` | Fill ratio. Values below `0` clamp to empty; values above `1` clamp to full |

**Option struct:** `WLX_Progress_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *sizing* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *border* | | | `border_color`, `border_width`, `roundness`, `rounded_segments` |
| `track_color` | `WLX_Color` | `{0}` | Track color. `{0}` = theme `progress.track`, falling back to `slider.track` |
| `fill_color` | `WLX_Color` | `{0}` | Fill color. `{0}` = theme `progress.fill`, falling back to `accent` |
| `track_height` | `float` | `0` | Inner bar height. `0` = theme default |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around the track rect. Rendered track height is additionally clamped to the inset height. unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side override. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side override. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side override. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side override. `< 0` falls back to `content_padding`. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

---

## Widget — `wlx_toggle`

```c
#define wlx_toggle(ctx, label, value, ...options)
// Returns: bool — true when toggled
```

Switch-style boolean control. Click or keyboard-activate it to flip `*value`.
The `label` may be `NULL`. The track is font-sized; in a content rect shorter than the font it shrinks
to 0.8 of the content height. With `.wrap`, the label wraps into the full
content height below the glyph row's top edge.

| Parameter | Type | Description |
|-----------|------|-------------|
| `label` | `const char *` | Label text shown beside the switch. May be `NULL` |
| `value` | `bool *` | Pointer to state — flipped when the toggle is activated |

**Option struct:** `WLX_Toggle_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *sizing* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *state* | | | `disabled`, `take_focus`, `out_focused`. See [`WLX_WIDGET_STATE_FIELDS`](#wlx_widget_state_fields--wlx_widget_state_defaults) |
| *typography* | | | `font`, `font_size`, `content_align`, `wrap` (default `false`) |
| `text_overflow` | `WLX_Text_Overflow` | `WLX_TEXT_OVERFLOW_CUT` | Whether a text that does not fit ends in `...`. See [Text that does not fit](WIDGETS.md#text-that-does-not-fit-wlx_text_overflow_fields) |
| `front_color` | `WLX_Color` | `{0}` | Label text. `{0}` = theme `foreground` |
| *stroke* | | | `border_color`, `border_width`, `roundness`, `rounded_segments`, shadow, glow. An unset `roundness` is `1.0` (a pill), not the theme's; the thumb takes the same roundness; `0` draws a square switch |
| `track_color` | `WLX_Color` | `{0}` | Inactive track color. `{0}` = theme `toggle.track`, falling back to `slider.track` |
| `track_active_color` | `WLX_Color` | `{0}` | Active track color. `{0}` = theme `toggle.track_active`, falling back to `accent` |
| `thumb_color` | `WLX_Color` | `{0}` | Thumb color. `{0}` = theme `toggle.thumb`, falling back to `foreground` |
| `hover_brightness` | `float` | `WLX_UNSET` | Hover brightness shift. Uses `theme->hover_brightness` when unset |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around the track + label content. Click/hover hit rect stays at the full slot rect. unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side override. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side override. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side override. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side override. `< 0` falls back to `content_padding`. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

---

## Widget — `wlx_radio`

```c
#define wlx_radio(ctx, label, active, index, ...options)
// Returns: bool — true when this frame's click changed the selection
```

Select-one radio control. Activating the widget sets `*active = index`; it
returns `true` only when that changed `*active` (a click on the option
already selected returns `false`). The `label` may be `NULL`.
The ring is font-sized; in a content rect shorter than the font it shrinks
to 0.8 of the content height. With `.wrap`, the label wraps into the full
content height below the glyph row's top edge.

| Parameter | Type | Description |
|-----------|------|-------------|
| `label` | `const char *` | Label text shown beside the ring. May be `NULL` |
| `active` | `int *` | Pointer to the currently selected index |
| `index` | `int` | Index represented by this radio button |

**Option struct:** `WLX_Radio_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *sizing* | | | See [Shared Option Field Macros](#shared-option-field-macros) |
| *state* | | | `disabled`, `take_focus`, `out_focused`. See [`WLX_WIDGET_STATE_FIELDS`](#wlx_widget_state_fields--wlx_widget_state_defaults) |
| *typography* | | | `font`, `font_size`, `content_align`, `wrap` (default `false`) |
| `text_overflow` | `WLX_Text_Overflow` | `WLX_TEXT_OVERFLOW_CUT` | Whether a text that does not fit ends in `...`. See [Text that does not fit](WIDGETS.md#text-that-does-not-fit-wlx_text_overflow_fields) |
| `front_color` | `WLX_Color` | `{0}` | Label text. `{0}` = theme `radio.label` |
| `ring_color` | `WLX_Color` | `{0}` | Ring color. `{0}` = theme `radio.ring`, falling back to `border` |
| `fill_color` | `WLX_Color` | `{0}` | Selected fill color. `{0}` = theme `radio.fill`, falling back to `accent` |
| `ring_border_width` | `float` | `WLX_UNSET` | Ring outline thickness. Uses theme radio/border defaults when unset |
| `hover_brightness` | `float` | `WLX_UNSET` | Hover brightness shift. Uses `theme->hover_brightness` when unset |
| `content_padding` | `float` | `WLX_UNSET` | Uniform inner inset around the ring + label content. Click/hover hit rect stays at the full slot rect. unset resolves to `0`; pass `WLX_PADDING_USE_THEME` for the theme default. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top-side override. `< 0` falls back to `content_padding`. |
| `content_padding_right` | `float` | `WLX_UNSET` | Right-side override. `< 0` falls back to `content_padding`. |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom-side override. `< 0` falls back to `content_padding`. |
| `content_padding_left` | `float` | `WLX_UNSET` | Left-side override. `< 0` falls back to `content_padding`. |
| `id` | `const char *` | `NULL` | Explicit widget ID. `NULL` = auto from call-site |

---

## Widget — `wlx_scroll_panel`

```c
#define wlx_scroll_panel_begin(ctx, content_height, ...options)
void wlx_scroll_panel_end(WLX_Context *ctx);
```

Scrollable container. Used as a begin/end pair with layout content between.
An end without a begin is a contract error: reported (see
[Error Reporting](#error-reporting)) and returned from; it never pops an
unrelated layout.

| Parameter | Type | Description |
|-----------|------|-------------|
| `content_height` | `float` | Total scrollable height in units. `WLX_SCROLL_AUTO_HEIGHT` (`-1`) = auto (measured from children) |

**Option struct:** `WLX_Scroll_Panel_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| *placement* | | | `pos`, `span`, `padding` |
| *sizing* | | | `overflow`, `slot_align`, `width`, `height`, min/max, `opacity` |
| `back_color` | `WLX_Color` | `{0}` | Panel background |
| `transparent_background` | `bool` | `false` | `true` draws no fill so the container shows through (distinct from `back_color = {0}` -> theme background) |
| `scrollbar_color` | `WLX_Color` | `{0}` | Scrollbar thumb color |
| *border* | | | `border_color`, `border_width`, `roundness`, `rounded_segments`. An unset `roundness` is `0`, a square panel, not the theme's; the scissor stays rectangular, so scrolled content can draw past a rounded corner |
| `scrollbar_hover_brightness` | `float` | `WLX_UNSET` | Scrollbar hover brightness shift. Uses `theme->hover_brightness` when unset |
| `scrollbar_width` | `float` | `WLX_UNSET` | Scrollbar width. unset = theme `scrollbar.width` |
| `wheel_scroll_speed` | `float` | `20.0` | Pixels per wheel tick (`0` reads as 20) |
| `show_scrollbar` | `bool` | `true` | Draw the scrollbar |
| `follow_focus` | `bool` | `true` | Widgets scrolled out of view are Tab stops, and the panel scrolls to the widget the keyboard focus moves to. `false` = the panel stays, and Tab skips what is out of view |
| `arrow_nav` | `bool` | `false` | The arrow keys move the focus among the widgets inside. See [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys) |
| `id` | `const char *` | `NULL` | Combined State + Scope ID. Keys the panel's own scroll state and scopes all descendant widget and state IDs for the full panel body. `NULL` = auto from call-site (no descendant scoping) |

---

## List Clipper — `wlx_list_clipper`

```c
float wlx_list_clipper_height(size_t item_count, float row_height, const float *item_offsets);
#define wlx_list_clipper_begin(ctx, item_count, row_height, ...options)
void  wlx_list_clipper_end(WLX_Context *ctx, WLX_List_Clipper *clip);
float wlx_list_clipper_item_height(const WLX_List_Clipper *clip, size_t i);
```

Virtualizes a long list inside a scroll panel: only the rows within the
viewport are produced, while spacers reserve the off-screen extent so the
scrollbar stays correct. Per-frame cost becomes proportional to *visible* rows
instead of total rows. Drive the panel with an explicit `content_height`
(`wlx_list_clipper_height`), not `WLX_SCROLL_AUTO_HEIGHT`. Outside a scroll
panel it is a contract error (see [Error Reporting](#error-reporting)).

```c
float h = wlx_list_clipper_height(count, ROW_H, NULL);   // fixed pitch
wlx_scroll_panel_begin(ctx, h, .id = "log");
    WLX_List_Clipper c = wlx_list_clipper_begin(ctx, count, ROW_H, .id = "rows");
    for (size_t i = c.first; i < c.last; i++) {
        // build row i
    }
    wlx_list_clipper_end(ctx, &c);
wlx_scroll_panel_end(ctx);
```

**Option struct:** `WLX_List_Clipper_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `id` | `const char *` | `NULL` | Stable id for the content layout (`NULL` = call-site) |
| `item_offsets` | `const float *` | `NULL` | Variable-height mode: prefix sums, length `item_count + 1`, monotonic with `[0] == 0`. `NULL` selects fixed pitch (`row_height`). |
| `overscan` | `float` | `0` | Extra units of rows built above/below the viewport |

**Result struct:** `WLX_List_Clipper` exposes `size_t first` and `size_t last` — the
range of rows to build, `[first, last)`: those that show, `overscan`, and in a scroll
panel that follows the keyboard focus two more at each end, for the keyboard to go on
to. Remaining fields are internal. A count
past `PTRDIFF_MAX` (a negative `int` converted) is reported as
`WLX_ERR_BAD_ARGUMENT` and builds no rows.

For variable-height rows, set each visible row's slot before building it:

```c
WLX_List_Clipper c = wlx_list_clipper_begin(ctx, count, fallback_h,
    .id = "rows", .item_offsets = offsets);
for (size_t i = c.first; i < c.last; i++) {
    wlx_layout_auto_slot_px(ctx, wlx_list_clipper_item_height(&c, i));
    // build row i
}
wlx_list_clipper_end(ctx, &c);
```

**Caveat:** rows outside `[first, last)` are not produced, so they receive no
ids, interactions, or persistent state that frame. Keep stateful or interactive
widgets out of virtualized rows, or widen the range with `overscan`. Tab goes
through all rows one by one, since the panel scrolls the next one into view; it
cannot jump to a row that is not built, and where two rows or more in succession
hold nothing to focus it may need `overscan` to get past them.

Pair with `wlx_set_cull_offscreen` to also trim over-drawn bounded fills; note
the clipper (not culling) is what bounds text-only rows, since text is never
culled.

---

## Compound Widget — `wlx_split`

```c
#define wlx_split_begin(ctx, ...options)
#define wlx_split_next(ctx, ...options)
void wlx_split_end(WLX_Context *ctx);
```

Two-pane split layout with independent scroll panels. Replaces the common
pattern of outer VERT wrapper + HORZ layout + two scroll panels (6 begin/end
pairs) with 3 calls. Each pane gets its own auto-height scroll panel;
the user creates their own inner layout inside each pane.

**Option struct:** `WLX_Split_Opt` (for `wlx_split_begin`)

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `first_size` | `WLX_Slot_Size` | `WLX_SLOT_PX(280)` | Width/size of the first (left) pane |
| `second_size` | `WLX_Slot_Size` | `WLX_SLOT_FLEX(1)` | Width/size of the second (right) pane |
| `fill_size` | `WLX_Slot_Size` | `WLX_SLOT_FLEX(1)` | Outer wrapper slot size (e.g. `WLX_SLOT_FILL_MIN(400)`) |
| `content_padding` | `float` | `WLX_UNSET` (4) | Uniform inner inset for the split container. See `WLX_CONTENT_PADDING_FIELDS`. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top padding override. Negative = inherit `content_padding` |
| `content_padding_right` | `float` | `WLX_UNSET` | Right padding override. Negative = inherit `content_padding` |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom padding override. Negative = inherit `content_padding` |
| `content_padding_left` | `float` | `WLX_UNSET` | Left padding override. Negative = inherit `content_padding` |
| `gap` | `float` | `0` | Space between the two pane slots; a negative value reads as `0` |
| `first_back_color` | `WLX_Color` | `{0}` | First pane scroll panel background. `{0}` = theme default |
| `id` | `const char *` | `NULL` | Scope ID: scopes all descendant widget and state IDs for the full split body (both panes). `NULL` = no scoping |

**Option struct:** `WLX_Split_Next_Opt` (for `wlx_split_next`)

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `back_color` | `WLX_Color` | `{0}` | Override second pane background color |

**Internal structure created by split:**

1. Outer VERT layout (1 slot, `fill_size`)
2. Inner HORZ layout (2 slots: `first_size`, `second_size`, with padding and `gap`)
3. First pane: auto-height scroll panel (`content_height = -1`)
4. *(user code for first pane)*
5. `wlx_split_next` closes first scroll panel, opens second
6. *(user code for second pane)*
7. `wlx_split_end` closes second scroll panel + both layouts

**Pairing check (every build):** a `split_depth` counter in `WLX_Context`
reports, through the error surface, a `wlx_split_next` or `wlx_split_end`
with no split open and a `wlx_split_end` whose second pane was never
opened (`WLX_ERR_UNBALANCED_END`). The second-pane check follows
`WLX_SPLIT_TRACK_DEPTH_MAX` (8) levels of nesting; deeper splits are
counted and pass unchecked.

---

## Compound Widget — `wlx_panel`

```c
#define wlx_panel_begin(ctx, ...options)
void wlx_panel_end(WLX_Context *ctx);
```

Capacity-based CONTENT layout with optional heading label. Replaces the
common pattern of `wlx_layout_begin_s` with N manually-counted
`WLX_SLOT_CONTENT` entries plus a heading label. The panel pre-allocates a
fixed number of CONTENT slots — unused slots measure 0px and have no visual
impact. Adding or removing child widgets requires no slot-count updates.

**Option struct:** `WLX_Panel_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `title` | `const char *` | `NULL` | Heading text. `NULL` = no heading (full capacity available for children) |
| `title_font_size` | `int` | `0` (18) | Heading font size; `<= 0` takes 18 |
| `title_height` | `float` | `0` (32) | Heading slot height in units; `<= 0` takes 32 |
| `title_align` | `WLX_Align` | `WLX_CENTER` | Heading text alignment |
| `title_back_color` | `WLX_Color` | `{0}` | Heading background color. `{0}` = theme surface |
| `back_color` | `WLX_Color` | `{0}` | Panel background color drawn behind the full panel area. `{0}` = transparent (surrounding container surface shows through) |
| `border_color` | `WLX_Color` | `{0}` | Panel border color. `{0}` = theme `border` |
| `border_width` | `float` | `WLX_UNSET` | Panel border thickness in units. unset inherits theme `border_width`; an explicit `0` keeps the panel borderless |
| `roundness` | `float` | `WLX_UNSET` | Corner roundness for the panel background and border (fraction of shorter side). unset inherits theme `roundness` (the bundled themes ship `0`); `0` = sharp corners |
| `corner_radius` | `float` | `0` | Absolute corner radius in units; `> 0` overrides `roundness`, `0` = unset. See [`WLX_BORDER_FIELDS`](#wlx_border_fields--wlx_border_defaults) |
| `border_color_top` / `_right` / `_bottom` / `_left` | `WLX_Color` | `{0}` | Per-side border color. `{0}` inherits `border_color`. See [Per-side container decor](#per-side-container-decor) |
| `border_width_top` / `_right` / `_bottom` / `_left` | `float` | `WLX_UNSET` | Per-side border width. `< 0` inherits `border_width`; `0` switches that edge off |
| `rounded_segments` | `int` | `WLX_UNSET` | Corner tessellation for rounded chrome. unset or `0` = theme `rounded_segments` |
| `gap` | `float` | `0` | Inter-slot spacing in the panel body; a negative value reads as `0` |
| *shadow / glow / gradient* | | off | Full container decor: `shadow_*`, `glow_*`, `gradient_top` / `gradient_bottom` fields, forwarded to the body layout. See [Shared Option Field Macros](#shared-option-field-macros) |
| `slot_back_color` / `slot_border_color` / `slot_border_width` | | `{0}` / `0` | Per-slot decor applied to every body slot |
| `arrow_nav` | `bool` | `false` | The arrow keys move the focus among the widgets inside. See [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys) |
| `clip` | `bool` | `false` | Clip panel content to the post-padding inner rect. Use when children might overflow the panel bounds |
| `content_padding` | `float` | `WLX_UNSET` (2) | Uniform inner inset for the panel layout. See `WLX_CONTENT_PADDING_FIELDS`. |
| `content_padding_top` | `float` | `WLX_UNSET` | Top padding override. Negative = inherit `content_padding` |
| `content_padding_right` | `float` | `WLX_UNSET` | Right padding override. Negative = inherit `content_padding` |
| `content_padding_bottom` | `float` | `WLX_UNSET` | Bottom padding override. Negative = inherit `content_padding` |
| `content_padding_left` | `float` | `WLX_UNSET` | Left padding override. Negative = inherit `content_padding` |
| `capacity` | `int` | `0` (32) | Maximum number of child widgets (excluding title); `<= 0` takes 32. Clamped to `WLX_CONTENT_SLOTS_MAX` (32) |
| `id` | `const char *` | `NULL` | Scope ID: scopes all descendant widget and state IDs for the full panel body. `NULL` = no scoping |

**Internal structure:**

1. VERT layout with `capacity` (+ 1 if title) CONTENT slots; `back_color`,
   `border_color`, `border_width`, and `roundness` are forwarded to the layout
   background draw pass
2. Optional heading label in the first slot
3. If `clip = true`, the panel body routes through the shared layout clip path
   (`WLX_Layout_Opt.clip`): a scissor is installed for the post-padding inner
   rect before children begin drawing. See [Layout clipping](#layout-clipping)
   for the boundary, effect-cropping, and intersection rules
4. `wlx_panel_end` closes the layout; `wlx_layout_end` is the single owner of
   the scissor release when `clip` was set

The panel does **not** create a scroll panel. Inside a split pane, the scroll
panel is already provided by `wlx_split_begin`. For standalone scrollable
panels, wrap in `wlx_scroll_panel_begin` / `wlx_scroll_panel_end`.

---

## Overlay — `wlx_overlay`

```c
#define wlx_overlay_begin(ctx, count, rect, ...options)
void wlx_overlay_end(WLX_Context *ctx);
```

Absolutely positioned subtree on the next layer: a linear layout of
`count` slots rooted at a window-space `rect`. Consumes no parent slot and
contributes nothing to content measurement. Draws over everything on lower
layers this frame, and its interactive widgets own hover and presses over
whatever they cover (previous-frame topmost arbitration; see
LAYOUT_MODEL.md section 9). Overlays nest one layer per level up to
`WLX_OVERLAY_MAX_LAYERS` (8, overridable pre-include).

**Option struct:** `WLX_Overlay_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `id` | `const char *` | `NULL` | Scope id for the overlay body |
| `sizes` | `const WLX_Slot_Size *` | `NULL` | Per-slot sizes (`NULL` = equal split); CONTENT unsupported |
| `orient` | `WLX_Orient` | `WLX_VERT` | Body orientation |
| `gap` | `float` | `0` | Gap between body slots; a negative value reads as `0` |
| `clip` | `bool` | `true` | Scissor body content to `rect` |
| `back_color` | `WLX_Color` | `{0}` | Panel fill (`{0}` = none) |
| `border_color` / `border_width` | | `{0}` / `0` | Panel border |
| `roundness` / `rounded_segments` | | `0` / `0` | Corner rounding |
| `content_padding` (+ per-side) | `float` | `WLX_UNSET` | Body inset |
| `arrow_nav` | `bool` | `false` | The arrow keys move the focus among the widgets inside. See [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys) |

---

## Widget — `wlx_dropdown`

```c
#define wlx_dropdown(ctx, label, selected, options, count, ...options)
// bool wlx_dropdown_impl(WLX_Context *ctx, const char *label, int *selected,
//                        const char **options, size_t count, ...)
```

Closed-face dropdown. The face styles like a button and shows
`options[*selected]` (`label` while out of range); clicking toggles an
overlay list anchored below at face width. Choosing writes `*selected`,
closes, and returns `true`. Escape or an outside press closes. Lists
taller than `max_list_height` scroll. A dropdown with no options never
opens. Opened with Enter or Space, the list takes the focus ring; Up and Down
move it, and it goes back to the face when the list closes. Persistent state:
`WLX_Dropdown_State` (open flag, the row with the ring), keyed like the face.

**Option struct:** `WLX_Dropdown_Opt` — shared placement, sizing, state,
typography (no wrap), `text_overflow`, color, border, and content-padding
fields for the face, plus:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `row_height` | `float` | `0` | List row height. `<= 0` = `font_size + 12` |
| `max_list_height` | `float` | `0` | List height cap. `<= 0` = `WLX_DROPDOWN_MAX_LIST_HEIGHT` (240, overridable) |
| `list_back_color` | `WLX_Color` | `{0}` | List panel + row fill. `{0}` = theme background |
| `list_border_color` | `WLX_Color` | `{0}` | `{0}` = face border color |
| `list_border_width` | `float` | `WLX_UNSET` | unset = face border width |
| `hover_brightness` / `hover_back_color` | | unset / `{0}` | Face and row hover treatment |
| `id` | `const char *` | `NULL` | Scope id (needed for loop-generated dropdowns) |

---

## Widget — `wlx_tooltip_for`

```c
#define wlx_tooltip_for(ctx, anchor, text, ...options)
// bool wlx_tooltip_for_impl(WLX_Context *ctx, WLX_Rect anchor, const char *text, ...)
```

Pointer-anchored single-line tip for `anchor`, shown after a hover delay
and clamped to the window. The timer runs only while the pointer is over
the anchor with the button up and on the anchor's layer. **Draw-only**: it
never appends interaction candidates, so it cannot steal hover or a
press. Returns whether the tip is showing. Persistent state:
`WLX_Tooltip_State` (hover timer).

**Option struct:** `WLX_Tooltip_Opt`

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `delay` | `float` | `WLX_UNSET` | Hover seconds before showing. `< 0` = 0.5 |
| `offset_x` / `offset_y` | `float` | `12` / `18` | Tip origin relative to the pointer |
| `content_padding` (+ per-side) | `float` | `WLX_UNSET` | Inner text inset; unset = 6 |
| `font` / `font_size` / `spacing` | | `0` | The tip text's font, size and extra tracking. `0` = theme / natural |
| `front_color` / `back_color` | `WLX_Color` | `{0}` | `{0}` = theme foreground / background |
| `border_color` / `border_width` | | `{0}` / `WLX_UNSET` | Unset = theme |
| `roundness` / `rounded_segments` | | `WLX_UNSET` | Unset = theme |
| `id` | `const char *` | `NULL` | State id override |

---

## Compound Widget — `wlx_menu`

```c
#define wlx_menu_begin(ctx, open, x, y, ...options)   // bool
#define wlx_menu_item(ctx, text, ...options)          // bool
void wlx_menu_end(WLX_Context *ctx);
```

Point-anchored overlay menu with a caller-owned open flag. Any caller
event sets `*open`; `wlx_menu_begin` returns whether the menu is open —
add items and call `wlx_menu_end` **only** on true. An item click,
Escape, or an outside press clears `*open`; a click on a nested
(sub)menu's item dismisses the whole chain. `wlx_submenu_begin` (or a
nested `wlx_menu_begin` for manual placement)
opens a submenu on the next layer. Nesting is capped at
`WLX_MENU_STACK_MAX` (4, overridable); a menu past the cap is reported
(`WLX_ERR_LIMIT`) and stays closed. Up and Down move the focus ring among the
items, Right opens a submenu, Left closes it; the ring comes in as a key opens
the menu and goes back as it closes (see
[By keyboard](WIDGETS.md#by-keyboard)). An item or submenu outside a menu
body, and a `wlx_menu_end` with no menu open, are reported and do
nothing. Persistent state: `WLX_Menu_State`
(previous frame's item count sizes the chrome; one-frame adaptation).

**Option structs:** `WLX_Menu_Opt` (begin), `WLX_Menu_Item_Opt` (item)

`WLX_Menu_Opt`:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `width` | `float` | `WLX_UNSET` | Unset = 180; `0` is a zero-width list |
| `row_height` | `float` | `0` | `<= 0` = `font_size + 12` |
| `item_padding` | `float` | `WLX_UNSET` | Item text left/right inset. `< 0` = 8 |
| *typography* | | | `font`, `font_size`, `content_align`, `spacing` |
| `text_overflow` | `WLX_Text_Overflow` | `WLX_TEXT_OVERFLOW_CUT` | Whether a text that does not fit ends in `...`. See [Text that does not fit](WIDGETS.md#text-that-does-not-fit-wlx_text_overflow_fields) |
| `front_color` / `back_color` | `WLX_Color` | `{0}` | `{0}` = theme foreground / background |
| `border_color` / `border_width` | | `{0}` / `WLX_UNSET` | Panel border. Unset = theme |
| `roundness` / `rounded_segments` | | `WLX_UNSET` | Unset = theme |
| `hover_brightness` / `hover_back_color` | | unset / `{0}` | Item hover treatment |
| `id` | `const char *` | `NULL` | Scope id (needed for loop-generated menus) |

`WLX_Menu_Item_Opt`:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `disabled` | `bool` | `false` | Disable the item |
| `take_focus` | `bool` | `false` | Ask for the keyboard focus, once each time it turns on |
| `out_focused` | `bool *` | `NULL` | Receives whether the item holds the focus ring, on every frame that draws it |
| `front_color` | `WLX_Color` | `{0}` | `{0}` = menu `front_color` |
| `keep_open` | `bool` | `false` | Clicking does not close the menu. Required on submenu trigger items; also for checkable items |

### `wlx_menu_button_begin`

```c
#define wlx_menu_button_begin(ctx, label, open, ...options)   // bool
```

Button-anchored variant: a face button (drawn every frame, consuming a
layout slot) that toggles `*open` and anchors the list below itself — the
first click opens, the second closes, like the dropdown face. The face
belongs to the menu's press scope, so pressing it never counts as an
outside press. Body contract, items, submenus, and every close path are
shared with `wlx_menu_begin` / `wlx_menu_end`. Use it for menu-bar /
toolbar menus; keep `wlx_menu_begin` for context menus and submenus,
where reopening at the summoning press's position is intended.

**Option struct:** `WLX_Menu_Button_Opt` — shared placement, sizing,
state, typography (no wrap), `text_overflow`, color, border,
content-padding, and hover fields for the face (`.width` sizes the face; intrinsic width follows the
label in CONTENT columns), plus the list fields:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `list_width` | `float` | `WLX_UNSET` | List width. Unset = the face's resolved width; `0` is a zero-width list |
| `row_height` | `float` | `0` | `<= 0` = `font_size + 12` |
| `item_padding` | `float` | `WLX_UNSET` | Item text left/right inset. `< 0` = 8 |
| `list_back_color` | `WLX_Color` | `{0}` | List panel + item fill. `{0}` = theme background |
| `list_border_color` | `WLX_Color` | `{0}` | `{0}` = face border color |
| `list_border_width` | `float` | `WLX_UNSET` | unset = face border width |
| `id` | `const char *` | `NULL` | Scope id (needed for loop-generated menus) |

### `wlx_submenu_begin`

```c
#define wlx_submenu_begin(ctx, open, ...options)   // bool
```

Submenu, valid only inside a menu body (asserts otherwise). No position
parameters: the list anchors flush to the parent panel's right edge at the
last emitted item's row (the trigger — make it a `.keep_open` item that
toggles `*open`). Options are `WLX_Menu_Opt`; every unset field inherits
the parent menu's resolved value, so a bare `wlx_submenu_begin(ctx, &open)`
matches its parent's styling (`content_align` / `spacing` / `text_overflow` inherit
whenever left at `WLX_LEFT` / `0` / `WLX_TEXT_OVERFLOW_CUT` - those are their defaults
and have no unset sentinel). Shares the parent's press scope (a press on
the trigger is an inside press, so it toggles cleanly) and all close
paths — a leaf click dismisses the submenu and every ancestor menu; body
and `wlx_menu_end` only when it returned true.

---

## Shared Option Field Macros

These X-macros inject fields into widget option structs. You never use them
directly — they define the fields available in widget `...options`.

### `WLX_LAYOUT_SLOT_FIELDS` / `WLX_LAYOUT_SLOT_DEFAULTS`

Injected fields: `pos`, `span`, `padding`. Widgets, layouts and grids all
take them.

### `WLX_WIDGET_SIZING_FIELDS` / `WLX_WIDGET_SIZING_DEFAULTS`

Injected fields: `overflow`, `slot_align`, `width`,
`height`, `min_width`, `min_height`,
`max_width`, `max_height`, `opacity`.

### `WLX_WIDGET_STATE_FIELDS` / `WLX_WIDGET_STATE_DEFAULTS`

Injected fields: `disabled`, `take_focus`, `out_focused`. Every widget that can
hold the keyboard focus has them
([State fields](WIDGETS.md#state-fields-wlx_widget_state_fields)). A custom
widget may embed them too, and then has to act on them
([Adding `.disabled` to a new widget](WIDGETS.md#adding-disabled-to-a-new-widget)).

### `WLX_TEXT_TYPOGRAPHY_FIELDS` / `WLX_TEXT_TYPOGRAPHY_DEFAULTS`

Injected fields: `font`, `font_size`, `content_align`, `wrap`, `spacing`.

`spacing` defaults to `0`, which means natural backend spacing.

### `WLX_TEXT_OVERFLOW_FIELDS` / `WLX_TEXT_OVERFLOW_DEFAULTS`

Injected field: `text_overflow`, `WLX_TEXT_OVERFLOW_CUT` by default. The label,
button, checkbox, toggle, radio, dropdown, menu and menu button have it.

### `WLX_TEXT_COLOR_FIELDS` / `WLX_TEXT_COLOR_DEFAULTS`

Injected fields: `front_color`, `back_color`.

### `WLX_BORDER_FIELDS` / `WLX_BORDER_DEFAULTS`

Injected fields: `border_color`, `border_width`, `roundness`, `corner_radius`,
`rounded_segments`, plus the eight per-side fields below.

A border is drawn inside the element's rect. Under an opaque border
(alpha 255, at least 1 unit wide) the fill reaches the border's centre
line, not the rect's edge: it is inset by half `border_width`, with its
corner radius reduced by as much. That way the fill's edge lies under the
border, and an anti-aliased backend never blends the fill through the
border's outer edge. Under a translucent or sub-pixel border, or one too
thick for the rect, the fill takes the whole rect. A gradient fill keeps
the colour of every row inside the border. The toggle and slider tracks
follow the same rule.

#### Absolute corner radius (`corner_radius`)

`corner_radius` (also injected by `WLX_CONTAINER_DECOR_FIELDS`) declares the
corner radius in **units**, where `roundness` is a fraction of the element's
shorter side. It defaults to `0` (unset); when `> 0` it overrides `roundness`
for that element. Resolution is central and at draw time: inside `wlx_draw_box`
the px value is converted to the fraction the backends already consume,
`clamp(2 * corner_radius / min(w,h), 0, 1)`, so the recorded command still
carries a fraction and no backend changes. Two differently sized elements with
the same `corner_radius` therefore render the same pixel corner. The field is
part of `WLX_BORDER_FIELDS`.

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `corner_radius` | `float` | `0` | Absolute px corner radius. `> 0` overrides `roundness`; `0` = unset (use `roundness` / theme roundness) |

Sentinel: `0` is "pixel mode off," not "0 px" — a literal sharp corner is still
`roundness = 0`. Values `>= min(w,h)/2` clamp to a full pill (fraction `1.0`).
Honored on the decor path (containers, grids, panels, scroll
panels) and on every widget's chrome box (`widget`, `label`, `button`, the
dropdown and menu-button faces, `inputbox`, `textarea`, `editor`, the
`checkbox` box and the `progress` track); accepted but ignored on the shapes
`slider`, `toggle`, `radio` and the scrollbar draw themselves. Only the fill
follows the radius; per-side borders stay sharp spans.

#### Per-side border colors and widths

Every bordered widget (and every container — see
[Per-side container decor](#per-side-container-decor)) also carries eight
optional per-side fields, part of `WLX_BORDER_FIELDS`, that override the
uniform `border_color` / `border_width` on individual edges:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `border_color_top` | `WLX_Color` | `{0}` | Top edge color. `{0}` inherits `border_color`. |
| `border_color_right` | `WLX_Color` | `{0}` | Right edge color. `{0}` inherits `border_color`. |
| `border_color_bottom` | `WLX_Color` | `{0}` | Bottom edge color. `{0}` inherits `border_color`. |
| `border_color_left` | `WLX_Color` | `{0}` | Left edge color. `{0}` inherits `border_color`. |
| `border_width_top` | `float` | `WLX_UNSET` | Top edge width. `< 0` inherits `border_width`; `0` switches the edge off. |
| `border_width_right` | `float` | `WLX_UNSET` | Right edge width. `< 0` inherits `border_width`; `0` switches the edge off. |
| `border_width_bottom` | `float` | `WLX_UNSET` | Bottom edge width. `< 0` inherits `border_width`; `0` switches the edge off. |
| `border_width_left` | `float` | `WLX_UNSET` | Left edge width. `< 0` inherits `border_width`; `0` switches the edge off. |

Sentinel rules:

- **Color `{0}`** on a side inherits the uniform `border_color`. To express a
  transparent / absent edge, set that side's *width* to `0` — not a zero color.
- **Width `< 0`** (the `WLX_UNSET` default) inherits the uniform `border_width`.
- **Width `0`** explicitly switches that side off.
- **Width `> 0`** wins for that side.

When all four resolved edges share one color and one width, the border draws
through the uniform rounded/sharp path, byte-for-byte identical to a
uniform-only border. When any edge differs, the fill draws as usual (rounded
when `roundness > 0`) and each edge with width `> 0` and a non-zero color draws
as an independent **sharp** rectangle span — per-side strokes never follow
corner roundness, so a rounded fill can show small corner gaps under a bevel or
single-edge accent. This is a documented trait of the bevel/bar aesthetic.

On the widget path, per-side colors receive the same hover tint and
disabled-state treatment as the uniform `border_color`, so beveled or
single-edge widgets keep their interaction feedback. Per-side fields apply only
to a widget's rectangular bounding chrome; pill/ring/circular indicators
(toggle thumb track, radio ring, circular checkbox mark) keep their existing
non-rectangular draw path and ignore these fields.

### `WLX_STROKE_FIELDS` / `WLX_STROKE_DEFAULTS`

Injected fields: `border_color`, `border_width`, `roundness`,
`rounded_segments`, and the shadow and glow fields. The toggle and the
slider take this group instead of `WLX_BORDER_FIELDS`: their shapes are
fixed (a track and a thumb), so they take no per-side border, corner
radius, corner mask or gradient. The fields mean what they mean in the
border group; the toggle resolves an unset `roundness` to `1.0`.

### `WLX_SHADOW_FIELDS` / `WLX_GLOW_FIELDS`

Embedded in `WLX_BORDER_FIELDS` (widgets) and `WLX_CONTAINER_DECOR_FIELDS`
(containers). Injected shadow fields: `shadow_color`, `shadow_offset_x`,
`shadow_offset_y`, `shadow_blur`, `shadow_layers`. Injected glow fields:
`glow_color`, `glow_spread`, `glow_rings`. All zero-initialize to "effect
disabled"; an effect emits only when its color is non-zero, and each numeric
knob resolves `<= 0` / `== 0` to the `WLX_Theme.shadow` / `WLX_Theme.glow` value
then a hard fallback. See
[WIDGETS.md § Glow and shadow fields](WIDGETS.md) for the full field table.

### Unset sentinels and request tokens

Every option field follows one of two unset rules (full taxonomy and
per-field tables in [SENTINEL.md](SENTINEL.md)):

| Name | Value | Meaning |
|------|-------|---------|
| Rule Z | `0` / `{0}` / `NULL` | Unset, only on fields where zero can never be a meaningful explicit value (colors, fonts, pointers, `font_size`, `min_*` / `max_*`, ...) |
| `WLX_UNSET` | `(-1)` | Unset on every numeric field where zero is a meaningful explicit value (`border_width`, `roundness`, `opacity`, `width`, `height`, `pos`, `content_padding`, the brightness shifts, ...). Converts to `int` and `float` fields alike; writing it explicitly means the same as omitting the field |
| `WLX_PADDING_USE_THEME` | `(-2.0f)` | Request token on the uniform `content_padding`: resolve unset sides to `WLX_Theme.padding` |
| `WLX_SCROLL_AUTO_HEIGHT` | `(-1.0f)` | Request token for `wlx_scroll_panel_begin`'s `content_height`: measure the content during the frame |

Brightness shifts (`hover_brightness`, `thumb_hover_brightness`,
`scrollbar_hover_brightness`, theme `disabled_brightness`) have the signed
domain `-1 < b <= 1`; `-1.0f` is their sentinel.

### `WLX_CONTENT_PADDING_FIELDS` / `WLX_CONTENT_PADDING_DEFAULTS`

Injected fields: `content_padding`, `content_padding_top`, `_right`,
`_bottom`, `_left`, all `WLX_UNSET` by default. An unset uniform resolves to
`0` on leaf widgets and to the compound widget's own inset:

| Constant | Value | Widgets |
|----------|-------|---------|
| `WLX_TEXT_FIELD_CONTENT_PADDING` | `10.0f` | `wlx_inputbox`, `wlx_editor` |
| `WLX_SPLIT_CONTENT_PADDING` | `4.0f` | `wlx_split_begin` |
| `WLX_PANEL_CONTENT_PADDING` | `2.0f` | `wlx_panel_begin` |
| `WLX_TOOLTIP_CONTENT_PADDING` | `6.0f` | `wlx_tooltip_for` |

Resolvers: `WLX_RESOLVE_CONTENT_PADDING(ctx, opt)` (leaf, default `0`) and
`WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, widget_default)`, both returning a
`WLX_Resolved_Padding`. They are internal: the macros and the type exist only
in the file that defines `WOLLIX_IMPLEMENTATION`.

### `WLX_CONTAINER_DECOR_DEFAULTS` / `WLX_CONTAINER_DECOR_DEFAULTS_CHROME`

`WLX_CONTAINER_DECOR_DEFAULTS` installs literal `0` chrome (`border_width`,
`roundness`, `rounded_segments`) for layouts, grids and slot styles, which
have no theme chrome. `WLX_CONTAINER_DECOR_DEFAULTS_CHROME(bw, rn, rs)` is
the parameterised form; `wlx_panel_begin` uses it with `WLX_UNSET` for all
three so the panel inherits the theme like a widget.

### Option defaults as values — `wlx_<widget>_opt_defaults()`

```c
WLXDEF WLX_Button_Opt wlx_button_opt_defaults(void);   // one per option struct
```

Returns the struct's defaults exactly as its `wlx_default_<widget>_opt`
macro installs them (each function is `return wlx_default_<widget>_opt();`).
The macros are the C11 call surface; these functions are the surface for
callers that cannot repeat designators - take the defaults, assign the
fields you want, and call the widget's `_impl` function:

```c
WLX_Button_Opt o = wlx_button_opt_defaults();
o.font_size = 24;
wlx_button_impl(ctx, "OK", o, __FILE__, __LINE__);
```

One function exists per option struct: `slot_style`, `grid`, `grid_auto`,
`layout`, `overlay`, `widget`, `label`, `button`, `dropdown`, `tooltip`,
`menu`, `menu_item`, `menu_button`, `checkbox`, `inputbox`, `slider`,
`stepper` and `stepper_int` (two sets of defaults for one struct), `separator`, `progress`, `image`, `toggle`, `radio`, `scroll_panel`,
`list_clipper`, `split`, `split_next`, `panel` (core) and `editor`
(`wollix_editor.h`).

Every option struct ends with `bool from_defaults`, set by the macro and so
by these functions and by every copy of a struct built from either. A
struct that reaches a widget entry with the flag clear (a zero-initialised
struct, which holds zeros where the defaults are non-zero) makes a
`WLX_DEBUG` build warn once per call site, naming the entry and the
defaults function to start from. Release builds never read the flag.

---

## Calling from C++

Wollix is compiled as C and called from C++. The public halves of
`wollix.h` and `wollix_editor.h` carry C linkage (`extern "C"`) and parse
as C++11 with one extension every compiler accepts (anonymous structs
inside a union; `-pedantic-errors` rejects it); the implementation is
compiled as C11 in one C translation unit that the C++ code links against.
The three adapter headers are not includable from C++: each stops the
build with an `#error` there (next paragraph). Defining `WOLLIX_IMPLEMENTATION` in a C++
translation unit is not supported.

**The C translation unit owns the backend adapter.** `wollix_raylib.h`,
`wollix_sdl3.h` and `wollix_wasm.h` are `static inline` bodies over
implementation internals and can only be included where
`WOLLIX_IMPLEMENTATION` is defined (this is true for multi-file C programs
too). Put `wlx_context_init_<backend>`, `wlx_<backend>_root_rect` and the
`wlx_begin` call with `wlx_process_<backend>_input` behind small C functions
the C++ side calls, and the adapter's frame-wait helper too when the loop
rests between frames (`wlx_raylib_wait_frame`, `wlx_sdl3_wait_frame`);
`wlx_end`, `wlx_context_destroy`, `wlx_frame_delay`, the frame requests
and everything else in the core are callable directly.

**Options come from the defaults functions.** Take
`wlx_<widget>_opt_defaults()`, assign fields, and call the struct-form
entry with the call site (the last two arguments are the call site: with the
ID stack they derive the widget id in every build and locate `WLX_DEBUG`
diagnostics; pass `__FILE__, __LINE__`):

```cpp
WLX_Button_Opt bo = wlx_button_opt_defaults();
bo.content_align = WLX_CENTER;
bo.border_width = 0;
if (wlx_button_impl(ctx, "OK", bo, __FILE__, __LINE__)) { /* ... */ }
```

Never brace-initialise an option struct (`WLX_Button_Opt o{};`, `= {}`, or
a C++20 designated initialiser): the defaults are non-zero, so the result is
zeros, not defaults, and a `WLX_DEBUG` build warns once per call site
through the `from_defaults` marker (see above). The `.field = value` macros
(`wlx_button(ctx, "OK", .content_align = WLX_CENTER)`) are the C11 surface
and are not available from C++.

**Struct-form entries.** One per option-taking call, same name with the
`_impl` suffix, the option struct by value, then `const char *file, int
line`:

| Entry | Options |
|---|---|
| `wlx_layout_begin_impl(ctx, count, orient, opt, file, line)` | `WLX_Layout_Opt` |
| `wlx_layout_begin_auto_impl(ctx, orient, slot_px, opt, file, line)` | `WLX_Layout_Opt` |
| `wlx_overlay_begin_impl(ctx, count, rect, opt, file, line)` | `WLX_Overlay_Opt` |
| `wlx_grid_begin_impl(ctx, rows, cols, opt, file, line)` | `WLX_Grid_Opt` |
| `wlx_grid_begin_auto_impl(ctx, cols, row_px, opt, file, line)` | `WLX_Grid_Auto_Opt` |
| `wlx_grid_begin_auto_tile_impl(ctx, tile_w, tile_h, opt, file, line)` | `WLX_Grid_Auto_Opt` |
| `wlx_grid_cell_impl(ctx, row, col, opt, file, line)` | `WLX_Slot_Style_Opt` |
| `wlx_slot_style_impl(ctx, opt, file, line)` | `WLX_Slot_Style_Opt` |
| `wlx_widget_impl(ctx, opt, file, line)` | `WLX_Widget_Opt` |
| `wlx_label_impl(ctx, text, opt, file, line)` | `WLX_Label_Opt` |
| `wlx_button_impl(ctx, text, opt, file, line)` | `WLX_Button_Opt` |
| `wlx_checkbox_impl(ctx, text, checked, opt, file, line)` | `WLX_Checkbox_Opt` |
| `wlx_inputbox_impl(ctx, label, buffer, buffer_size, opt, file, line)` | `WLX_Inputbox_Opt` |
| `wlx_editor_impl(ctx, label, buffer, buffer_cap, length, opt, file, line)` | `WLX_Editor_Opt` |
| `wlx_slider_impl(ctx, label, value, opt, file, line)` | `WLX_Slider_Opt` |
| `wlx_stepper_impl(ctx, label, index, options, count, opt, file, line)` | `WLX_Stepper_Opt` |
| `wlx_stepper_int_impl(ctx, label, value, opt, file, line)` | `WLX_Stepper_Opt` |
| `wlx_separator_impl(ctx, opt, file, line)` | `WLX_Separator_Opt` |
| `wlx_progress_impl(ctx, value, opt, file, line)` | `WLX_Progress_Opt` |
| `wlx_image_impl(ctx, texture, opt, file, line)` | `WLX_Image_Opt` |
| `wlx_toggle_impl(ctx, label, value, opt, file, line)` | `WLX_Toggle_Opt` |
| `wlx_radio_impl(ctx, label, active, index, opt, file, line)` | `WLX_Radio_Opt` |
| `wlx_scroll_panel_begin_impl(ctx, content_height, opt, file, line)` | `WLX_Scroll_Panel_Opt` |
| `wlx_list_clipper_begin_impl(ctx, item_count, row_height, opt, file, line)` | `WLX_List_Clipper_Opt` |
| `wlx_split_begin_impl(ctx, opt, file, line)` | `WLX_Split_Opt` |
| `wlx_split_next_impl(ctx, opt, file, line)` | `WLX_Split_Next_Opt` |
| `wlx_panel_begin_impl(ctx, opt, file, line)` | `WLX_Panel_Opt` |
| `wlx_dropdown_impl(ctx, label, selected, options, count, opt, file, line)` | `WLX_Dropdown_Opt` |
| `wlx_tooltip_for_impl(ctx, anchor, text, opt, file, line)` | `WLX_Tooltip_Opt` |
| `wlx_menu_begin_impl(ctx, open, x, y, opt, file, line)` | `WLX_Menu_Opt` |
| `wlx_submenu_begin_impl(ctx, open, opt, file, line)` | `WLX_Menu_Opt` |
| `wlx_menu_button_begin_impl(ctx, label, open, opt, file, line)` | `WLX_Menu_Button_Opt` |
| `wlx_menu_item_impl(ctx, text, opt, file, line)` | `WLX_Menu_Item_Opt` |

`wlx_get_state_impl(ctx, size, file, line)` takes no options. The `_end` calls, the interaction and input queries, the
theme and utility functions are plain functions and need no substitute.

**Literal helpers.** `WLX_RGBA`, every `WLX_SLOT_*` macro and
`WLX_TEXT_STYLE_DEFAULT` expand, under `__cplusplus`, to a
brace-initialised prvalue with the casts C++11 list-initialisation needs,
so `WLX_SLOT_PX(px)` with an `int` argument is fine. `WLX_SIZES` is C-only (an array compound literal has no C++
expression form): name the array and pass the count and pointer.

```cpp
static const WLX_Slot_Size sizes[] = { WLX_SLOT_PX(44), WLX_SLOT_FLEX(1) };
WLX_Layout_Opt lo = wlx_layout_opt_defaults();
lo.sizes = sizes;
wlx_layout_begin_impl(ctx, 2, WLX_VERT, lo, __FILE__, __LINE__);
```

**Build.** The C translation unit needs the override-warning suppression
(`-Wno-initializer-overrides` on clang, `-Wno-override-init` and
`-Wno-override-init-side-effects` on gcc) and,
on MSVC, `/std:c11 /Zc:preprocessor` (Visual Studio 2019 16.8 or later).
The C++ translation units need nothing beyond the include path (and no
`-pedantic-errors`, for the anonymous structs above). `make test` builds
and runs `tests/standalone/test_cpp_path.cpp`, a C++11 caller over the
implementation compiled as C11, on both g++ and clang++; the Windows CI
leg runs it under `cl`.

---

## Theme Presets

```c
extern const WLX_Theme wlx_theme_dark;
extern const WLX_Theme wlx_theme_light;
extern const WLX_Theme wlx_theme_glass;
```

Three built-in theme presets. Set before `wlx_begin()`:

```c
ctx->theme = &wlx_theme_dark;    // default if theme is NULL
ctx->theme = &wlx_theme_light;
ctx->theme = &wlx_theme_glass;
```

---

## Backend — Raylib

**Header:** `wollix_raylib.h`  
**Prerequisite:** `#include <raylib.h>` before `#include "wollix.h"`

### `wlx_context_init_raylib`

```c
static inline void wlx_context_init_raylib(WLX_Context *ctx);
```

Set all `ctx->backend` function pointers to Raylib implementations.

### `wlx_process_raylib_input`

```c
static inline void wlx_process_raylib_input(WLX_Context *ctx);
```

`WLX_Input_Handler` callback. Reads mouse, keyboard, and mouse wheel from
Raylib and populates `ctx->input`. The wheel is passed through raw on both
axes (`GetMouseWheelMoveV`); the input contract forbids adapter-side
quantizing or debouncing.

Key presses come from Raylib's key queue (`GetKeyPressed`), so a key
pressed and released between two frames is still reported, as pressed and
no longer down. The adapter drains the queue after every poll it sees, as
it drains `GetCharPressed`: an application that reads either queue itself
gets what Wollix has not taken, which is nothing most of the time. When
the application reads the key queue first, before its frame, Wollix reads
those presses from Raylib's key state with the modifiers held, as it did
before it read the queue; a quick tap inside one frame is then lost to it.
Read keys through `wlx_is_key_pressed`, or with Raylib's own
`IsKeyPressed`, which still works.

Each frame takes its batch of presses and text as every adapter does (see
"Presses in the order they were made" under
[`WLX_Input_State`](#wlx_input_state)); what is Raylib's own
is how a press gets its modifiers and its text. Raylib passes no modifiers
with its queue, so each press takes the modifiers held after the poll
before, plus those pressed ahead of it in the same poll; one pressed after
it is not its. What Raylib cannot tell is release order: a modifier let go
within the same poll as a later press counts for that press (Ctrl up, then
F, inside one poll, reads as Ctrl+F). A poll is a frame, or a slice of
`wlx_raylib_wait_frame`.

Raylib's character queue does not interleave with its key queue, so the
characters are put back between the presses by counting: within a poll,
each key that types a character is followed by the next one, keys Wollix
does not map (the comma, the key beside the left Shift on ISO keyboards)
included. A key types none with Ctrl
held, or Cmd on Apple, or the left Alt elsewhere, which is when GLFW
delivers none; the right Alt is taken as AltGr, which types. Keypad keys
are not counted: whether they type depends on Num Lock, which Raylib does
not expose. A character that no counted key typed throws the count off
for the rest of its poll: a held key's auto-repeat, a dead key, an input
method's commit, a keypad digit, the right Alt on a layout without AltGr,
AltGr on Windows read as Ctrl+Alt, or a Raylib platform other than GLFW.

### `wlx_backend_raylib`

```c
static inline WLX_Backend wlx_backend_raylib(void);
```

Returns a `WLX_Backend` struct with all Raylib function pointers. Called
internally by `wlx_context_init_raylib`.

### `wlx_font_from_raylib`

```c
static inline WLX_Font wlx_font_from_raylib(Font *font);
```

Convert a pointer to a Raylib `Font` into a `WLX_Font` handle. Pass to widget
options or theme fields:

```c
static Font my_font;
static WLX_Theme theme;
my_font = LoadFontEx("myfont.ttf", 24, NULL, 0);
theme = wlx_theme_dark;
theme.font = wlx_font_from_raylib(&my_font);
ctx->theme = &theme;
```

Load a font at the size you draw it at, and once more for every other size: see
[Loading fonts for Raylib](#loading-fonts-for-raylib).

### `wlx_raylib_root_rect`

```c
static inline WLX_Rect wlx_raylib_root_rect(void);
```

The root rect for `wlx_begin`, in units: `{0, 0, GetScreenWidth(),
GetScreenHeight()}`, the space Raylib draws and reports the mouse in
under any scale. Prefer it to `GetRenderWidth`, which is the framebuffer
in units and twice the drawable space on a 2x display under
`FLAG_WINDOW_HIGHDPI`.

### `wlx_raylib_wait_frame`

```c
static inline void wlx_raylib_wait_frame(WLX_Context *ctx);
```

Wait until the next frame is needed. Call it once per loop iteration,
after `EndDrawing`, in a loop that reads its input through
`wlx_process_raylib_input`:

```c
wlx_end(ctx);
EndDrawing();
wlx_raylib_wait_frame(ctx);
```

Calling it is the whole opt-in: a loop that never calls it draws every
frame, as before. It acts on [`wlx_frame_delay`](#wlx_frame_delay):

| Delay | The helper |
|-------|------------|
| `0` | Returns at once. So does input that `EndDrawing`'s own poll already brought |
| Negative | Blocks in one `PollInputEvents` under Raylib's event waiting and returns when a window event ends that. While it watches a gamepad it sleeps in slices instead, until input arrives, for a second at most |
| Greater than `0` | Sleeps in slices of at most [`WLX_RAYLIB_WAIT_SLICE`](#wlx_raylib_wait_slice) (1/240 s), `WaitTime` then `PollInputEvents`, until input arrives or the delay has passed |

**No input is lost.** A Raylib poll erases what the poll before it
brought: press edges, repeat flags, the wheel, the character queue, a
close request, a resize. The helper looks after every poll and returns at
the first sign of any of them, before a second poll can run. It watches
mouse motion, the wheel, every mouse button and every keyboard key (not
only the ones Wollix maps, so the application's own `IsKeyPressed` reads
keep their edges), typed characters, a close request, a resize, a focus
change and a content-scale change. The characters and key presses it
takes from Raylib's queues while looking reach the next frames through
`wlx_process_raylib_input`, and while key presses or text wait for frames
of their own, it returns at once.

**Frame time.** From the helper's first call on, the adapter reports frame
time from its own clock (`GetTime`), the wait included, so timers see
real time. That holds in an iteration that skips the helper too (a loop
that waits only while idle, `if (!animating) wlx_raylib_wait_frame(ctx);`):
Raylib's own frame time takes a wait in one frame late, and would count it
twice. `GetFrameTime` and `GetFPS` are Raylib's own and say little in a
loop that waits; read [`wlx_frame_time`](#wlx_frame_time). A loop
that never calls the helper gets `GetFrameTime` exactly, as before.

**Cost.** With nothing scheduled the wait blocks and uses no processor
time, unless it watches a gamepad. While a delay is pending (a blinking caret, a tooltip's delay)
Raylib's `WaitTime` spins for part of every interval: about 5 % of one
core where it was measured, however few frames are drawn.

**Input latency.** With nothing scheduled, input ends the wait at once.
While a delay is pending, no Raylib call can end a sleep early, so input
that arrives during a slice is seen when the slice ends: about 2 ms later
on average at the default slice, 4.2 ms at most. A focused text field
always has a delay pending (its caret's next blink), so this is the case
while typing. [`WLX_RAYLIB_WAIT_SLICE`](#wlx_raylib_wait_slice) sets the
slice.

**Limits.**

- A timed wait cannot see the window being uncovered, because no public
  Raylib call reports it. On an X server without a compositor the window
  is repainted when the wait ends, not before. The blocking wait wakes
  for it, and the wait that watches a gamepad ends once a second for it.
- An application that reads `GetCharPressed` or `GetKeyPressed` itself,
  beside Wollix, does not see the characters and key presses the helper
  took.
- The helper leaves Raylib's event waiting switched off. It takes the
  place of `EnableEventWaiting`; the two do not combine.
- Of gamepads it watches the one
  [`wlx_raylib_set_gamepad_nav`](#wlx_raylib_set_gamepad_nav) switched on, and
  that only for the presses that become keys. Gestures are not watched. An
  application that draws from those, from its own animation or from data
  arriving elsewhere asks with `wlx_request_frame` or
  `wlx_request_frame_after`, or does not call the helper.
- It serves one context per window, as the adapter's input does.
- The blocking wait needs a platform that honours Raylib's event waiting:
  the desktop GLFW platform, Raylib's default. Raylib 5.5's SDL, RGFW, DRM
  and Android platforms never read that flag, so there the blocking branch
  returns after one poll and the loop does not rest. Nothing is lost.
- In a [`WLX_FRAME_CHECK`](#wlx_frame_check) build it never waits. On
  Raylib's web platform, where the browser owns the loop, it returns at
  once.

It uses only functions that `raylib.h` declares.

### `WLX_RAYLIB_WAIT_SLICE`

```c
// #define WLX_RAYLIB_WAIT_SLICE (1.0 / 240.0)
```

The longest sleep of [`wlx_raylib_wait_frame`](#wlx_raylib_wait_frame)
while a delay is pending, in seconds. Define it before including
`wollix_raylib.h`. The default is `1.0 / 240.0`.

Input that arrives during a slice waits for the slice to end: half a slice
on average, a whole one at most. Raylib's `WaitTime` spins for the last
5 % of every sleep whatever its length, so a shorter slice adds only the
wakes and polls. Measured on one machine with a caret blinking (a Linux
laptop, Raylib's desktop GLFW platform, a Raylib built without
optimisation, where each poll costs more than in a release build):

| Slice | Mean wait for a key | Processor time |
|-------|---------------------|----------------|
| `1.0 / 60.0` (before) | 8.2 ms | 5.4 % of one core |
| `1.0 / 120.0` | 3.9 ms | 5.1 % |
| `1.0 / 240.0` (default) | 1.9 ms | 4.6 % |
| `1.0 / 480.0` | 1.0 ms | 6.2 % |

A shorter slice than the default trades processor time for latency; a
longer one saves no processor time. The SDL3 helper and the web host wake on input
at once and have no such setting.

### `wlx_raylib_set_gamepad_nav`

```c
typedef struct {
    float repeat_delay;     // seconds a direction is held before it repeats; 0 = 0.40
    float repeat_interval;  // seconds between its repeats; 0 = 0.12
    float stick_threshold;  // how far the stick must lean, 0 to 1; 0 = 0.5
    bool  no_shoulders;     // the shoulder buttons do nothing
} WLX_Gamepad_Nav_Opt;

static inline void wlx_raylib_set_gamepad_nav(int gamepad, WLX_Gamepad_Nav_Opt opt);
```

Lets a gamepad press keys. `gamepad` is Raylib's number, `0` for the first; a
negative one switches it off, which is the default. Call it once at start-up,
or in every frame:

```c
wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
```

| Gamepad | Key |
|---------|-----|
| D-pad, left stick | Up, Down, Left, Right |
| Lower face button (A on an Xbox gamepad) | Enter |
| Right face button (B) | Escape |
| Shoulder buttons | Shift+Tab, Tab |

The arrows need a container with `.arrow_nav` to move the focus in; see
[Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys). Open
dropdowns and menus take them as they are.

- **The presses are key presses** to the rest of the library and to your
  application: `wlx_is_key_pressed` reports them, a held direction as repeats
  (`wlx_is_key_actuated`), and a click made with A has `by_key` set.
  `wlx_is_key_down` does not report them.
- **Modifiers held on the keyboard do not count for them.** A press waits for a
  frame in which no key, click, wheel turn or typed text could need those.
- **What is held already does nothing until it is let go,** when the gamepad is
  switched on or connected, or when the window comes to the front. So the A that
  started a level does not press a button in the menu after it. A button that went
  down while your program did not call the adapter does nothing either.
- **In the background it does nothing.** Raylib reports a gamepad to a window that
  is not in front too.
- **[`wlx_raylib_wait_frame`](#wlx_raylib_wait_frame) wakes for the presses.** For
  that it looks 240 times a second while the gamepad is connected and the window is
  in front, at about the cost of a blinking caret. Without a gamepad it blocks as
  before; on a platform where connecting one is no window event, it is noticed with
  the next event.
- To use the same buttons in a game, switch it off while you play:
  `wlx_raylib_set_gamepad_nav(in_menu ? 0 : -1, (WLX_Gamepad_Nav_Opt){0})`. Do so too
  when the game runs without any Wollix frames: a stick that leans as the menu comes
  back would be a press.

The setting is the adapter's, not a context's. The SDL3 adapter and the web host
have no such function yet.

### Loading fonts for Raylib

Load a font once for every size you draw it at. Raylib draws letters from the
picture `LoadFontEx` makes of them, and shrinks or enlarges that picture when the
text has another size. Shrunk, the same letter looks bold in one word and thin in
the next, the more the smaller it gets. Enlarged, it is blurred.

```c
// The font at `path` for text drawn at `size`.
static Font load_font(const char *path, int size)
{
    float scale = IsWindowState(FLAG_WINDOW_HIGHDPI) ? GetWindowScaleDPI().x : 1.0f;
    int px = (int)((float)size * scale + 0.5f);     // what `size` is on this display
    Font font = LoadFontEx(path, px, NULL, 0);
    Font twice = LoadFontEx(path, 2 * px, NULL, 0); // for the widths of the letters
    for (int i = 0; i < font.glyphCount && i < twice.glyphCount; i++) {
        font.glyphs[i].advanceX = (twice.glyphs[i].advanceX + 1) / 2;
    }
    UnloadFont(twice);
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}
```

Use the font at the size it was loaded for: `.font = wlx_font_from_raylib(&title)`
with `.font_size = 28` for a `title` from `load_font("myfont.ttf", 28)`.

- **The second load is for the widths.** Raylib cuts the width of every letter down to
  a whole pixel. On small text that is easy to see: at 18 px a line can be 5 % too
  narrow. Half of the width at twice the size, rounded, is the nearest whole pixel.
- **Call it after `InitWindow`,** when the display's scale is known.
- **At a scale such as 1.25** text is sharpest at sizes that give whole pixels there: 16
  and 20, not 18.
- **More than 8 fonts at a time?** Define `WLX_RAYLIB_GLYPH_TABLE_FONTS` as their number
  before you include `wollix_raylib.h`. The adapter keeps a lookup table for that many
  fonts, and drawing with more is slower.

### High-DPI with Raylib

Set `FLAG_WINDOW_HIGHDPI` before `InitWindow`; Raylib then draws, clips
and reports the mouse in screen units and scales to the framebuffer
itself, and the adapter's `get_content_scale` reports that scale
(`GetWindowScaleDPI().x` under the flag, 1.0 without it; on macOS the
framebuffer is always the retina one, so the scale applies either way).
Text crispness stays with the application, because it owns the fonts:
load each one at its nominal size times `GetWindowScaleDPI().x`, as in
[Loading fonts for Raylib](#loading-fonts-for-raylib), and ask widgets for the
nominal size as before. Raylib's built-in bitmap font has no scaled variant and
stays soft on a scaled display. The adapter starts each run of text on a
whole device pixel, at 1.0 too; the glyphs after the first follow the font's
advances, which are whole pixels when the atlas is loaded at the size it is
drawn at. Raylib's scissor takes whole screen
units, so a clip edge on a device-grid boundary between units (33.5 at
2x) is rounded and may sit one device pixel off; the adapter rounds each
edge on its own so the error never compounds. Requires Raylib 5.6 (5.5
reports the pixel size from `GetScreenWidth` after a resize under the
flag on X11 and Windows).

```c
SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
InitWindow(800, 600, "app");
// Load the fonts from here on: GetWindowScaleDPI() knows the display now.
```

### `WLX_RAYLIB_TEXT_CACHE_CAP`

```c
// #define WLX_RAYLIB_TEXT_CACHE_CAP 2048
```

Set the fixed capacity of the Raylib backend's measurement cache before
including `wollix_raylib.h`. The default is `2048`. Initially
suggested `256` based on the analysis estimate of 100–300 unique
`(font, font_size, spacing, text)` tuples per frame; Validation
captured ~1700 unique tuples on the warmed Theme Lab Dark workload at
1920×1080 (the same working-set surprise that raised the SDL3 default from
`256` to `1024` during validation), so the Raylib default has
been raised to `2048` to keep steady-state hit rate above the 95 % target.

Setting the cap to `0` disables the cache; the public surface remains and
behavior matches the pre-cache path. The `text_cache_*` perf counters report
zero in cap-zero builds. Mirrors the SDL3 `WLX_SDL3_TEXT_CACHE_CAP = 0`
disable contract.

The table is sized to the smallest power of two strictly greater than
`CAP × 5/3` (load factor below 0.6 at full cap; default `2048` → `4096`
slots). Probe walks visit at most `WLX_RAYLIB_TEXT_CACHE_PROBE_LIMIT` slots
before declaring a miss. The Raylib and web adapters run their tables on
one index in the core, so they look up, evict and clear alike.

### `WLX_RAYLIB_TEXT_CACHE_PROBE_LIMIT`

```c
// #define WLX_RAYLIB_TEXT_CACHE_PROBE_LIMIT 8
```

Linear-probe window length for the open-addressed Raylib measurement cache.
Default `8`. Lookups walk up to this many slots before declaring a miss,
starting at the key's home: the text hash, offset by a mix of the font,
size and spacing. So one string in many styles (the core measures a space
in every style it lays out) does not crowd one window.

A miss whose window holds no free slot evicts the entry used longest ago.
Entries carry the frame of their last use, counted by the adapter's
frame-time callback, which the core calls once per frame. So the strings
a frame repeats survive a table filled by everything measured before
them: other pages of an application, or a long document paged through.

### `WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS`, `WLX_RAYLIB_GLYPH_TABLE_FONTS`

```c
// #define WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS 512
// #define WLX_RAYLIB_GLYPH_TABLE_FONTS 8
```

Size the Raylib backend's glyph tables before including
`wollix_raylib.h`. Raylib finds a glyph with `GetGlyphIndex`, a linear
search over `font.glyphs`, and its `DrawTextEx` runs that search twice for
every glyph it draws. The adapter draws text with `DrawTextEx`'s own
placement and looks each glyph up once, through a per-font table from
codepoint to glyph index.

- `WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS` is the number of codepoints a table
  covers, from 0. The default `512` covers ASCII, Latin-1 and Latin
  Extended-A. A codepoint at or above it takes Raylib's search, once per
  glyph.
- `WLX_RAYLIB_GLYPH_TABLE_FONTS` is the number of fonts that hold a table
  at one time. The default is `8`. One font more takes the slot that was
  handed out longest ago, and its table fills again as it draws.
- Setting either to `0` compiles the tables out. Every glyph then takes
  the search, still once.

The tables are static: `fonts × codepoints × 4` bytes, 16 KB at the
defaults. An entry is filled the first time its codepoint is drawn or
measured, and is checked against the font on every read, so a font that
is unloaded and reloaded at the same address never draws from a stale
entry. A codepoint the font lacks (Raylib's `?` fallback) is not
remembered and takes the search each time.

Text that contains a line break, and a font Raylib cannot index, are
passed to `DrawTextEx` unchanged.

### `wlx_raylib_text_cache_clear`

```c
static inline void wlx_raylib_text_cache_clear(void);
```

Flush backend-owned Raylib measurement-cache state. Implementation is
constant-time: every cache entry stores its generation at write time, and
the flush bumps a backend-local generation counter so all stored entries
become stale on the next lookup. The static table is never scanned at flush
time; the next store into a stale slot displaces it transparently. The
`text_cache_*` perf counters are also reset.

Auto-called from `wlx_context_init_raylib`, and by the adapter when the
core's text environment changes (a style transform, or a content-scale
change), at the next `wlx_process_raylib_input`, as on the web. Callers **must** invoke this
before `UnloadFont()` on any Raylib `Font` previously passed to the backend:
cached measurements are keyed by the `Font *` address and a freshly-loaded
font reusing that address would produce wrong cached widths. The auto-call
covers the typical lifecycle, and the generation-bump cost is constant-time,
so calling defensively is cheap.

Cache key shape: `(font_handle, font_size_bits, spacing_bits, text_len,
text_hash)` where the float fields are bit-cast 32-bit reinterpretations and
`text_hash` is a 64-bit FNV-1a over the byte range. Color is **not** part of
the key; color is applied per draw via `style.color` in
`wlx_raylib_draw_text_slice`, which is not cached. Cache hits never call
`MeasureTextEx`; misses call it once and store the result.

The flush also releases the glyph tables (see
`WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS`). They do not depend on it: each
entry is checked against its font when it is read.

### `wlx_raylib_measure_text_slice`

```c
static inline void wlx_raylib_measure_text_slice(const char *text, size_t slice_len,
        WLX_Text_Style style, float *out_w, float *out_h, void *user);
```

The adapter's `measure_text` callback: it measures an explicit byte span.
Cache lookup happens before any
copy work; on a miss the slice is always copied through `WLX_CStr_Tmp` (a
`WLX_TEXT_RANGE_STACK_CAP`-byte stack buffer, 1024 by default; `wlx_alloc`
beyond it) before `MeasureTextEx`.

### `wlx_raylib_measure_text_advances`

```c
static inline size_t wlx_raylib_measure_text_advances(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user);
```

Exposed via the optional `WLX_Backend.measure_text_advances` callback.
Accumulates per-glyph advances exactly as `MeasureTextEx` does for a single
line (base-size `advanceX` per glyph, one scale-factor multiply, plus
`(codepoints - 1) * spacing`), so callback-built geometry matches the
whole-prefix slice measures bit-for-bit on Raylib's additive model.
Every call copies the slice the same way as the slice measure; this path is
uncached.

### Raylib Setup Pattern

```c
#include <raylib.h>

#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_raylib.h"

int main(void) {
    InitWindow(800, 600, "My App");
    SetTargetFPS(60);

    WLX_Context ctx = {0};
    wlx_context_init_raylib(&ctx);

    while (!WindowShouldClose()) {
        wlx_begin(&ctx, wlx_raylib_root_rect(), wlx_process_raylib_input);
            BeginDrawing();
                ClearBackground((Color){ 27, 27, 27, 255 });
                // ... widgets ...
            wlx_end(&ctx);
            EndDrawing();
        wlx_raylib_wait_frame(&ctx);   // optional: rest until a frame is needed
    }

    wlx_context_destroy(&ctx);
    CloseWindow();
}
```

---

## Backend — SDL3

**Header:** `wollix_sdl3.h`  
**Prerequisite:** `#include <SDL3/SDL.h>` before `#include "wollix.h"`

### `wlx_context_init_sdl3`

```c
static inline void wlx_context_init_sdl3(WLX_Context *ctx, SDL_Window *window, SDL_Renderer *renderer);
```

Set all `ctx->backend` function pointers to SDL3 implementations. Installs an
SDL event watch for the mouse wheel, committed text and composition events,
key auto-repeat, window focus loss (it clears a composition) and window moves
(it re-sends the composition anchor). Text input is not started here: the
composition anchor starts it while an editable text widget has focus and stops
it when focus leaves.

Call it again to re-bind a context to a replacement window, or after an
`SDL_Quit` / `SDL_Init` cycle: the adapter's window state (see
`wlx_backend_sdl3`) starts clean, the retained text of the renderer before
is dropped, the event watch is installed again (once: a second call does
not add a second watch), and the context's last pushed
composition anchor is cleared, so a field that keeps its focus starts text
input on the new window on the next frame. The adapter serves one window at
a time.

### `wlx_sdl3_ime_hints`

```c
static inline void wlx_sdl3_ime_hints(void);
```

Call before `SDL_Init`. Sets `SDL_HINT_IME_IMPLEMENTED_UI` to
`"composition"`: Wollix draws the composition string inline in its text
widgets, so the platform must not draw its own composition window (candidate
lists stay the platform's). On X11 platforms the process also takes the
environment's `LC_CTYPE` when it still has the `"C"` default, because Xlib
walks every composition string with `mblen()`, and under `"C"` such a walk can
hang inside the event pump. Where no other character type is available the
hint is left unset and the platform draws the composition.

### `wlx_process_sdl3_input`

```c
static inline void wlx_process_sdl3_input(WLX_Context *ctx);
```

`WLX_Input_Handler` callback for SDL3. Calls `SDL_PumpEvents()` and reads
mouse/keyboard state. Re-reads the window's display scale
(`SDL_GetWindowDisplayScale`) for the frame and converts the mouse from
window coordinates to units through `SDL_RenderCoordinatesFromWindow`.

Key presses come from the adapter's event watch, each with the modifiers
of its own event (`key.mod`), not from the polled key state, and wait with
SDL's committed text, in the order they came, for the frames that take
them; each frame takes its batch as every adapter does (see "Presses in
the order they were made" under [`WLX_Input_State`](#wlx_input_state)).
So a key pressed and released between two frames is still reported, as
pressed and no longer down, and Ctrl+F let go before its frame still
reads as Ctrl+F. A frame with no press reads the held modifiers
(`SDL_GetModState`). A press made while 64 already wait is read from the
polled state's edge.

### `wlx_backend_sdl3`

```c
static inline WLX_Backend wlx_backend_sdl3(SDL_Renderer *renderer);
```

Returns a `WLX_Backend` struct with all SDL3 function pointers, and binds
the adapter to `renderer`: its window state (the wheel, committed-text and
composition buffers, the text input flags and anchor, the key repeats, the
mouse buttons' previous state, the system cursors and the frame clock) is
reset to its defaults, so call it once per window, not per frame.

### `wlx_sdl3_root_rect`

```c
static inline WLX_Rect wlx_sdl3_root_rect(void);
```

The root rect for `wlx_begin`, in units: the renderer's output size in
pixels over the window's display scale, which the call re-reads (once per
frame: the input handler reuses the value, so the root and the sample the
core receives agree). Create the window with
`SDL_WINDOW_HIGH_PIXEL_DENSITY` to get a dense backing store on displays
that offer one. The adapter converts every geometry callback and the clip
rect from units to pixels itself, never through `SDL_SetRenderScale`, and
rasterises its font variants at `font_size * scale`, so text is crisp at
any scale without application work; measures come back in units. It
assumes the renderer's own scale and logical presentation are left at
their defaults. The scale is read from the renderer's window, so a table
built with `wlx_backend_sdl3(renderer)` directly gets it too.

### `wlx_sdl3_wait_frame`

```c
static inline void wlx_sdl3_wait_frame(WLX_Context *ctx);
```

Wait until the next frame is needed. Call it once per loop iteration,
after `SDL_RenderPresent` and before the application polls its events, on
the thread that runs the event loop:

```c
wlx_end(ctx);
SDL_RenderPresent(renderer);
wlx_sdl3_wait_frame(ctx);
```

Calling it is the whole opt-in: a loop that never calls it draws every
frame, as before. It acts on [`wlx_frame_delay`](#wlx_frame_delay):

| Delay | The helper |
|-------|------------|
| `0` | Returns at once |
| Negative | Waits for an event (`SDL_WaitEvent`) |
| Greater than `0` | Waits for an event no longer than the delay (`SDL_WaitEventTimeout`, the delay rounded up to a whole millisecond) |

**No input is lost.** The event that ends the wait stays in the queue for
the application's own `SDL_PollEvent` loop, and the adapter's event watch
sees wheel, text and key events as they arrive, whoever pumps. While key
presses or text wait for frames of their own, the helper returns at once.

**Frame time** needs nothing: the adapter's frame time is already the
real time between frames, the wait included.

**A quit ends the wait.** A quit (`SDL_EVENT_QUIT`) or a window's close
request queued since the helper's previous call makes it return at once.
A loop told to stop draws an unchanged frame on its way out, which
schedules nothing, so an idle application would otherwise sit in the wait
until some other event came. The call that returns for the quit uses it
up: an application that cancels the quit ("save changes?") waits normally
from the next call on. A loop that skips the helper once it is ending,
`if (running) wlx_sdl3_wait_frame(ctx);`, needs none of this.

**Waking from elsewhere.** Any SDL event ends the wait, a window event or
one the application pushes (`SDL_PushEvent`, from any thread) included.
An application whose picture changes for a reason Wollix cannot see asks
with `wlx_request_frame` or `wlx_request_frame_after` on the loop's
thread, or pushes an event. In a
[`WLX_FRAME_CHECK`](#wlx_frame_check) build the helper never waits, and
under Emscripten, where the browser owns the loop, it returns at once.

### `wlx_texture_from_sdl3`

```c
static inline WLX_Texture wlx_texture_from_sdl3(SDL_Texture *texture, int width, int height);
```

Convert an SDL3 texture to a `WLX_Texture` handle.

### `wlx_font_from_sdl3`

```c
static inline WLX_Font wlx_font_from_sdl3(TTF_Font *font);
```

Convert a pointer to an SDL_ttf `TTF_Font` into a `WLX_Font` handle. The
helper is emitted when SDL_ttf is available at include time. Pass the returned
handle to widget options or theme fields:

```c
static WLX_Theme theme;
TTF_Font *font = TTF_OpenFont("myfont.ttf", 18.0f);
theme = wlx_theme_dark;
theme.font = wlx_font_from_sdl3(font);
ctx->theme = &theme;
```

SDL_ttf shapes text (through HarfBuzz when it is linked) in the font's
default, left-to-right direction. Do not call `TTF_SetFontDirection` with
`TTF_DIRECTION_RTL`, `TTF_DIRECTION_TTB` or `TTF_DIRECTION_BTT` on a font
handed to Wollix: the core's text geometry is logical-order and left to
right, a right-to-left direction makes `measure_text_advances`
report visual-order cluster edges, and the core clamps such a run: every
unit edge inside it collapses onto the first reported value, so the run
keeps one width and every caret offset inside it lands on the same x
(reported as `WLX_ERR_BACKEND_ANSWER` in `WLX_DEBUG` builds). Right-to-left
text renders in logical order, which for a Hebrew or Arabic run means
mirrored.

### `WLX_SDL3_FONT_VARIANT_CAP`

```c
// #define WLX_SDL3_FONT_VARIANT_CAP 32
```

Set the fixed capacity of the SDL3 backend's effective-font variant table
before including `wollix_sdl3.h`. The default is `32`. Each live entry owns a
`TTF_CopyFont`-derived `TTF_Font *` keyed by the base `TTF_Font *`, font size,
spacing, content scale, and the base font generation snapshot. When the table is full, Wollix
evicts the least-recently-used variant and closes it synchronously with
`TTF_CloseFont`. Variant eviction first cascade-evicts every retained
`TTF_Text` entry that referenced the variant, so retained text cannot dangle
past its variant's lifetime.

### `WLX_SDL3_TEXT_CACHE_CAP`

```c
// #define WLX_SDL3_TEXT_CACHE_CAP 4096
```

Set the fixed capacity of the SDL3 backend's retained `TTF_Text` cache before
including `wollix_sdl3.h`. The default is `4096` (raised from the
gallery-sized `1024` to cover an editor viewport's working set; with the
editor's retained line geometry the steady-state working set has since
collapsed to viewport-line scale, so lowering it back is a candidate).
Each live entry owns a
`TTF_CreateText`-derived `TTF_Text *` keyed by `(variant, length,
fnv1a64(text bytes))`, with the bytes themselves stored for
collision-rejecting hit verification. The table runs on the same core index
as the Raylib and web caches, sized the same way: the smallest power of two
above `CAP × 5/3` slots (`8192` at the default). A lookup reads at most
`WLX_SDL3_TEXT_CACHE_PROBE_LIMIT` slots whatever the fill (the
`text_cache_probe_steps` perf counter) and never scans the table. A miss
whose window is full destroys the entry used longest ago in it, counted in
frames by the adapter's frame-time callback, so the strings a frame repeats
survive a table every earlier page filled. The table is about 1.1 MiB of
static storage at the default (`104`-byte entries beside `40`-byte index
slots).
Setting the cap to `0` disables retention
at compile time; every measurement and draw then falls back to the Stage 1
per-call `TTF_CreateText` path against the resolved variant. The retained cache
also depends on backend-owned font variants — if `WLX_SDL3_FONT_VARIANT_CAP` is
`0`, retention is automatically disabled regardless of `WLX_SDL3_TEXT_CACHE_CAP`.

### `WLX_SDL3_TEXT_CACHE_PROBE_LIMIT`

```c
// #define WLX_SDL3_TEXT_CACHE_PROBE_LIMIT 8
```

Slots a retained-text lookup reads, from the key's home (the text hash,
offset by a mix of the variant), before it misses. Default `8`, as on Raylib
and the web. A miss whose window holds no free slot destroys the entry used
longest ago in it.

### `WLX_SDL3_TEXT_INLINE_CAP`

```c
// #define WLX_SDL3_TEXT_INLINE_CAP 64
```

Set the maximum text length, in bytes, that the SDL3 backend stores inline in a
retained `TTF_Text` cache entry before including `wollix_sdl3.h`. The default
is `64`. Strings longer than this threshold are heap-allocated via Wollix's
`wlx_alloc` for byte-exact collision verification; the heap allocation is freed
when the entry is evicted or destroyed. Heap activity is exposed by the
`text_cache_heap_allocs` and `text_cache_heap_frees` perf counters.

### `wlx_sdl3_text_cache_clear`

```c
static inline void wlx_sdl3_text_cache_clear(void);
```

Flush backend-owned SDL3 text state. The teardown order is fixed:

1. Destroy every retained `TTF_Text *` and free any heap-owned text bytes
   (depends on the renderer text engine and on backend-owned font variants).
2. Close every live backend-owned font variant with `TTF_CloseFont` and reset
   variant LRU bookkeeping (depends on user-owned base fonts).
3. Destroy the lazily-created SDL_ttf renderer text engine and reset the
   renderer-identity / failure-latch fields used to detect renderer changes.

Safe to call before the first text draw, between frames, and around
`SDL_Renderer` replacement; on builds where SDL_ttf is unavailable the call is
a no-op. On renderer change, the backend internally evicts retained text before
destroying the old engine without requiring an explicit flush call from the
host.

Custom-font measurement and draw resolve a backend-owned effective-font variant
before touching SDL_ttf. Variants are created lazily from the user-provided
base `TTF_Font *`, keyed by `(base_font, font_size, spacing, content scale,
base_generation)`,
bounded by `WLX_SDL3_FONT_VARIANT_CAP`, and invalidated when
`TTF_GetFontGeneration(base_font)` no longer matches the stored snapshot. On
the variant path, SDL3 custom fonts honor `style.spacing` for both measurement
and draw because spacing is applied once when the variant is published.

When the renderer text engine is available, custom-font draws and
measurements go through a backend-owned retained `TTF_Text` cache layered on
top of the variant cache:

- Cache entries are keyed by `(variant, slice_len, fnv1a64(text bytes))`. Color
  is **not** part of the key — `TTF_SetTextColor` is applied per draw with a
  `last_color_rgba32` redundancy skip when the requested color matches the
  last applied color.
- Measurement (`wlx_sdl3_measure_text_slice`) returns the cached
  `TTF_GetTextSize` dimensions, warming the draw cache from build phase so
  steady-state draw is a hash lookup plus `TTF_DrawRendererText` against an
  already-rasterized atlas.
- Draw (`wlx_sdl3_draw_text_slice`) reuses the retained `TTF_Text *` across
  frames; per-frame `TTF_CreateText` / `TTF_DestroyText` cost approaches the
  count of newly observed strings rather than the count of draw commands.
- Retention is bounded by `WLX_SDL3_TEXT_CACHE_CAP`. When a lookup's probe
  window is full, the window's least recently used entry is destroyed
  synchronously with `TTF_DestroyText`.
- Hash collisions are detected by storing the original bytes;
  on collision the entry is evicted and treated as a miss.
- Variant eviction (LRU or `TTF_GetFontGeneration` change) cascade-evicts every
  retained entry that referenced the variant before the variant `TTF_Font *`
  is closed.
- Renderer change destroys retained text before the renderer text engine, so
  retained `TTF_Text` objects cannot outlive the engine they depend on.

If variant creation fails, the backend falls back to the shared base font with
the legacy `TTF_SetFontSize` path, and SDL3 custom-font spacing is ignored on
that fallback. If retained-cache resolution fails (helper returns NULL), the
backend falls back to the Stage 1 per-call `TTF_CreateText` path against the
variant. The deepest fallback remains `TTF_RenderText_Blended` /
`SDL_CreateTextureFromSurface`, which runs only when the renderer text engine
itself is unavailable.

The retained `TTF_Text` cache uses a default cap of
`WLX_SDL3_TEXT_CACHE_CAP = 4096` (see the knob's entry above for sizing
history).

The optional `WLX_Backend.measure_text_advances` callback
(`wlx_sdl3_measure_text_advances`) resolves one shaped `TTF_Text` for the
run — reusing the retained cache entry when present, creating a transient
one on miss — and walks its cluster geometry (`TTF_GetTextSubString` /
`TTF_GetNextTextSubString`) to fill unit-end advances. A cluster's rect
is the ink box of its glyphs, so each unit end reports the shaped pen
position: the rect's left edge minus the glyph's left bearing (the `minx`
of `TTF_GetGlyphMetrics`). The run end reports the run's `TTF_GetTextSize`
width. Unit ends that fall inside a shaped cluster snap to the cluster's
trailing edge, the next cluster's pen (with the core's grapheme-cluster
units only ligatures and clusters beyond the core's four-rule
approximation reach the snap). A glyph whose bearing it cannot know (a
contextual alternate or ligature glyph, a mark joined to its base), a
right-to-left cluster or a decreasing position ends the fill early, and
the core measures the rest of the run by prefix. It registers only when
SDL_ttf >= 3.3.0 (the same floor as the font-variant machinery); older
builds stay on the per-unit measure fallback with no behavior change.
Advances are the cell positions the shaped draw uses, so carets and
colour-span pieces land on them. They match whole-prefix measures except
for rounding (the draw floors each pen, a prefix measure rounds its width
up, so up to 1px where advances are fractional) and a kern pair across
the cut, which the shaped position includes.

Callers that close SDL_ttf fonts directly must call
`wlx_sdl3_text_cache_clear()` before `TTF_CloseFont()` on any base font handle
previously passed to the SDL3 backend, since backend-owned variants are derived
from those base fonts and retained `TTF_Text` entries reference those variants.

### SDL3 Setup Pattern

```c
#include <SDL3/SDL.h>

#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_sdl3.h"

int main(void) {
    wlx_sdl3_ime_hints();   // before SDL_Init: Wollix draws the composition
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Window *win = SDL_CreateWindow("My App", 800, 600,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *ren = SDL_CreateRenderer(win, NULL);

    WLX_Context ctx = {0};
    wlx_context_init_sdl3(&ctx, win, ren);

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
        }
        wlx_begin(&ctx, wlx_sdl3_root_rect(), wlx_process_sdl3_input);
            SDL_SetRenderDrawColor(ren, 27, 27, 27, 255);
            SDL_RenderClear(ren);
            // ... widgets ...
        wlx_end(&ctx);
            SDL_RenderPresent(ren);
        if (running) wlx_sdl3_wait_frame(&ctx);   // optional: rest until a frame is needed
    }

    wlx_context_destroy(&ctx);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
}
```

---

## Backend — WASM

Defined in `wollix_wasm.h` (bare wasm32, no libc; the JS host is
`web/wollix_wasm.js`). Build with `clang --target=wasm32-unknown-unknown
-nostdlib` plus `web/wlx_libc_shim.c`; `make wasm-site` packages the
dashboard showcase. Every `WLX_Backend` callback is bridged to a wasm import
in the `"wlx"` module (`draw_rect`, `draw_text_slice`, `measure_text_advances`,
`draw_texture`, `begin_scissor`, `get_frame_time`, `content_scale`,
`clipboard_get_into`, `clipboard_set`, `set_cursor`, ...); structs are flattened to scalars and
`WLX_Color` is packed as one `uint32_t` (`0xRRGGBBAA`). Some imports are
taken only by a module that uses them:
- `schedule_frame`, by
  [`wlx_wasm_schedule_frame`](#wlx_wasm_schedule_frame);
- `font_load`, `font_unload` and `font_generation`, by
  [`wlx_wasm_font_load`](#wlx_wasm_font_load--wlx_wasm_font_unload);
- `keep_shortcut`, by [`wlx_wasm_keep_shortcut`](#wlx_wasm_keep_shortcut);
- `perf_now_ns`, by `WLX_WASM_PERF_TIMESTAMP` (below).

The host provides them all.

### `wlx_context_init_wasm`

```c
static inline void wlx_context_init_wasm(WLX_Context *ctx);
```

Set all `ctx->backend` function pointers to the wasm-import implementations
(`wlx_backend_wasm()`): every required callback, both slice text callbacks,
`measure_text_advances`, `draw_texture`, the clipboard pair, `set_cursor`,
`get_content_scale` (`devicePixelRatio`), `set_text_input_area` (the hidden
text proxy) and `set_input_claims` (what a shared page keeps from the page
around it, see [Sharing the page](#sharing-the-page)).
`draw_gradient_v`, `draw_shadow` and `draw_glow` stay `NULL` (software
fallbacks). Under `WLX_PERF` it installs a timer only when
`WLX_WASM_PERF_TIMESTAMP` is defined; the module then imports `perf_now_ns`,
a monotonic clock in nanoseconds, which `web/wollix_wasm.js` provides.

### `wlx_process_wasm_input`

```c
static inline void wlx_process_wasm_input(WLX_Context *ctx);
```

The host writes `WLX_Input_State` straight into wasm memory before each
`wlx_wasm_frame` call (pointer events with pointer capture, touch, raw wheel
on both axes, three buttons with one-frame press edges, the keys held and
their auto-repeat, the modifiers held, whether the command key is Cmd, and
the composition string with its cursor and clause). Key presses, each with
its own event's modifiers, and UTF-8 committed text it hands to the
module's key queue as the browser delivers them, through functions the
module exports itself (`wlx_wasm_key_press`, `wlx_wasm_key_text`,
`wlx_wasm_keys_waiting`; no build flag). `wlx_process_wasm_input` copies the
block into `ctx->input` and takes the frame's batch of presses and text from
the queue, as every adapter does (see "Presses in the order they were made"
under [`WLX_Input_State`](#wlx_input_state)); while presses or text wait, the
host runs their frames in the same animation tick. The application defines `WLX_Input_State wlx_wasm_input_state`
and the build exports it (`-Wl,--export=wlx_wasm_input_state`); the host
reads the struct's address from that exported global once, at init. The
header `_Static_assert`s every field offset the host's `INPUT_OFFSETS` table
relies on (`mouse_right_down` 10, `command_is_super` 14, `wheel_delta` 16,
`keys_down` 24,
`keys_repeated` 152, `modifiers` 216, `text_input` 220, `preedit` 348,
`preedit_sel_len` 480, size 484) and the two text capacities, so a layout
change fails the build until the JS table is updated. The host's
`set_text_input_area` import places and focuses a hidden text proxy at
the caret line so the browser's input method engages there; composition
and dead keys reach the widgets through it. The app exports
`wlx_wasm_init` / `wlx_wasm_frame(width, height)` (see
`demos/dashboard/dashboard.c`).

### `wlx_wasm_keep_shortcut`

```c
static inline bool wlx_wasm_keep_shortcut(WLX_Key_Code key);
```

Keep a key's shortcuts from the browser. Without it Ctrl+F reaches the
application and opens the browser's find bar too, and the bar takes what is typed
next. Name each key the application uses, once, in `wlx_wasm_init`:

```c
wlx_wasm_keep_shortcut(WLX_KEY_F);    // Ctrl+F, Cmd+F on a Mac
wlx_wasm_keep_shortcut(WLX_KEY_G);    // Ctrl+G, Cmd+G on a Mac
wlx_wasm_keep_shortcut(WLX_KEY_F3);   // F3
```

The application reads the keys as before, with `wlx_mod_command_down` and
`wlx_is_key_pressed`.

| Key | Kept from the browser |
|-----|-----------------------|
| A letter, a digit, Space | With the command key |
| Any other key | Alone and with the command key |

- **Shift makes no difference.** `WLX_KEY_F3` covers Shift+F3, and `WLX_KEY_I`
  covers Ctrl+Shift+I, the developer tools, as well as Ctrl+I.
- **Typing is not affected.** A plain F still types an F. Alt alone and Ctrl+Alt
  are never kept by an entry, since they type characters: Ctrl+Alt is AltGr on
  Windows.
- **C, X and V are refused,** since their shortcuts are the browser's way to the
  system clipboard. The call then returns `false` and the browser's console says
  so; a value that is no key is refused too.
- **An entry stays until the page is closed,** also while the application has no
  use for the key. Naming a key again changes nothing. A key named later than
  `wlx_wasm_init` is kept from then on.
- **Ctrl+N, Ctrl+T and Ctrl+W never reach a page in a browser tab.** Do not build
  on them.
- **The command key is the one `wlx_mod_command_down` reads:** Cmd in a browser on
  a Mac, an iPad or an iPhone, Ctrl elsewhere. The host asks the browser for its
  platform once, when the page starts. On a Mac, Ctrl+F is then no shortcut of the
  application, and the browser gets it.

Keys that are not named behave as before: shortcuts with Ctrl or Cmd, and the F
keys, go to both the application and the browser.

### Sharing the page

The web host has two modes.
- **A whole page:** the canvas is the page. It takes every key it maps
  without a click, Tab never leaves it (the focus ring wraps), and the wheel
  and touch are always its own.
- **A shared page:** the canvas sits among other content, in an iframe on
  another page or beside other HTML, and behaves as one control of that
  page.

The host picks the mode at start. `data-wlx-page="shared"` or `"whole"` on
the canvas decides. Without it, a page in a frame is shared and any other
page is whole.

```html
<canvas id="wlx-canvas" data-wlx-page="shared" aria-label="Log viewer"></canvas>
```

In a shared page:
- **Keys go to the application only while the canvas has the browser's
  focus.** The canvas joins the page's Tab order (`tabindex="0"` unless the
  page set one), and a click or a Tab brings the focus in. Until then the
  page's own controls get every key: an HTML field beside the canvas takes
  typing, and Space and the arrows on a page button do what the browser
  does. When the focus leaves, the host lets go of the keys and sets
  `keyboard_away`, and the core drops its focus ring and the typing focus.
  Another window coming to the front does not count: back in the browser,
  the application's focus is where it was.
- **Tab leaves at the ring's edge.** Tab past the last Tab stop, or Shift+Tab
  before the first, goes on to the page, from a text field too. Coming
  back, Tab lands on the first stop and Shift+Tab on the last. The core
  says which Tab it would use through `set_input_claims`.
- **Two things keep Tab, each with the standard way out.** A focused editor
  inserts Tab: press Escape, then Tab. An open popup (a menu, a dropdown
  list) keeps its own ring: Up and Down move it, Escape closes the popup.
- **The wheel scrolls the application only where something would move.**
  Over a list or an editor short of its end in the wheel's direction, the
  application scrolls; at its end, over the rest of the canvas, and with
  Ctrl held (the browser's zoom, a trackpad pinch), the page scrolls or
  zooms. A trackpad gesture that starts where the page scrolls stays the
  page's to its end. The core says which wheel directions it would use
  through `set_input_claims`, for where the pointer was at the last frame.
- **Touch pans the page until a tap.** A swipe that starts on the canvas
  moves the page and presses nothing in the application. The first tap (a
  finger or a pen) reaches the application as a click when it lifts, and
  engages the canvas: from then on every touch on it is the application's
  (`touch-action: none`), so sliders, scrollbars and selections drag. The
  canvas lets go when it loses the keyboard or a press lands elsewhere in
  its document; the next swipe on it moves the page again.
- **A frame that gets the focus hands it to the canvas,** so a page that
  focuses the frame (from a "Run" button, say) lands in the application.
- **The page owns the canvas's look.** Give the canvas an accessible name
  (`aria-label`), and style its focus outline as the page likes. The
  application draws its own ring on the widget that holds the focus.

A framed application that should keep the full-page behaviour sets
`data-wlx-page="whole"`.

### `wlx_wasm_schedule_frame`

```c
static inline void wlx_wasm_schedule_frame(WLX_Context *ctx);
```

Tell the host when the next frame is needed. Call it once per frame,
after `wlx_end`, inside the exported frame function:

```c
wlx_end(ctx);
wlx_wasm_schedule_frame(ctx);
```

Call it as well after a request made between frames, in the export that
received the data, so that a resting loop wakes for it:

```c
wlx_request_frame(ctx);         // the new data changes the picture
wlx_wasm_schedule_frame(ctx);   // outside the frame export: acts at once
```

Calling it is the whole opt-in. It passes
[`wlx_frame_delay`](#wlx_frame_delay) to the host through the
`schedule_frame(seconds)` import and returns immediately: on the web the
host owns the loop, so nothing waits here. A module that never calls it
does not import `schedule_frame`, and the host then runs a frame on every
animation tick, as before.

| Scheduled | The host (`web/wollix_wasm.js`) |
|-----------|---------------------------------|
| `0` | Runs the next frame on the next animation tick |
| Greater than `0` | Runs no frame until the delay has passed, then one |
| Negative | Runs no frame until something wakes the loop |

Inside the frame export the host acts on the value once the frame returns.
Anywhere else it acts at once, and only to bring a frame sooner: `0` wakes
the loop, a positive delay sets the timer unless a frame is already on its
way or due earlier, and a negative value changes nothing.

**What wakes the loop:** pointer, wheel and keyboard events, the
composition proxy's events, paste, copy and cut, window focus and blur, a
canvas that changed size, a changed device-pixel ratio, and a page shown
again. Size and pixel ratio are also compared twice a second without
drawing, since not every browser reports every such change. The host's
frame cap keeps applying.

**Frame time.** After a frame that scheduled a wait, the next frame's
time is the real time that passed, however long: a tab hidden for an hour
while a caret blinks gives a first frame of an hour. After a frame that
asked for the next at once, and in a module that never schedules, the
host clamps frame time to 0.25 s, as it always did, so a page that draws
every frame does not jump after a background tab. An application that
steps an animation by frame time bounds the step itself.

**Diagnosis.** Two query parameters on the page: `?wlx_continuous=1` runs
a frame on every tick whatever the application scheduled, which tells a
picture frozen by a missed wake from one frozen by anything else;
`?wlx_frame_stats=1` exposes `window.__wlx_frame_stats__` with `frames`,
the number of frames run, and `scheduled`, what the last one asked for.
In a [`WLX_FRAME_CHECK`](#wlx_frame_check) build the call always asks for
the next frame.

An application whose picture changes for a reason Wollix cannot see asks
with `wlx_request_frame` or `wlx_request_frame_after` before this call.

### `wlx_wasm_font_load` / `wlx_wasm_font_unload`

```c
static inline WLX_Font wlx_wasm_font_load(const char *path);
static inline void     wlx_wasm_font_unload(WLX_Font font);
```

Load a font file on the web.
- **The path:** a URL relative to the page, for example
  `"fonts/JetBrainsMono-Regular.ttf"`, served beside it. An absolute URL
  follows the browser's cross-origin rules.
- **The handle:** returned at once and nonzero, for the theme's `font`
  or an option's `.font`, as a native handle is. `WLX_FONT_DEFAULT` for
  a NULL or empty path.
- **The load:** the host fetches the file in the background and builds
  the face from its bytes.

```c
WLX_Font mono = wlx_wasm_font_load("JetBrainsMono-Regular.ttf");  // in wlx_wasm_init
```

- **Start-up:** the host holds the first frame until every face
  requested inside `wlx_wasm_init` has loaded or failed, for at most
  three seconds. Text then draws in the loaded face from the first
  frame. No frame runs during the hold: not one that init asks for
  (`wlx_wasm_schedule_frame`), nor the one a Ctrl+C or Ctrl+X runs for
  the clipboard. A frame asked for during the hold runs when it ends.
- **A face that arrives later,** or one loaded after start-up, swaps in
  on the next frame. The host wakes a resting loop for it, and
  `wlx_process_wasm_input` has the core measure text again once.
- **Until a face has loaded,** and for good if its load failed, its
  handle draws in the default face, the browser's sans-serif. A failure
  is reported once on the console, with the path and the reason.
- **`wlx_wasm_font_unload`** removes a face. Text still drawn with its
  handle draws in the default face, re-measured. On native backends a
  closed font must not be used; here it is harmless.
- **Imports:** a module that never loads a font takes none of the three
  font imports.

### Text on the web

How the web host measures and draws text, beside the two font calls
above.

- **Faces.** Handle 0 draws in the browser's sans-serif. A loaded face
  draws in a family of its own, with sans-serif behind it for glyphs it
  lacks. So CJK and emoji in a monospace face come from the browser's
  fallback faces at their own widths, and do not line up in columns.
- **Caret positions.** The host answers `measure_text_advances` in time
  linear in the run. It classifies each face once: the default face at
  start-up, a loaded face when it arrives. To do so it measures a sample
  of kerning pairs, digit pairs and ligature-prone sequences at 64 px,
  each whole and as the sum of its characters.
  - **A face whose widths add up** (no kerning, no ligature that changes
    width; a monospace face such as JetBrains Mono) is answered by the
    running sum of its units' widths, each measured once per face and
    size. The classification proves the sum for the face's own ASCII, so
    an all-ASCII run takes the sum as it is.

    Other text can take its width from its neighbours: glyphs from a
    fallback face (the browser picks one per run, so CJK punctuation is
    wider beside CJK), joining forms, conjuncts, jamo. So a run with any
    other unit is also measured whole once. If that agrees with the sum
    within 0.01 px, the sum stands. Otherwise each position is the run
    so far measured whole: exact, at a cost that grows with the square
    of the run's length. The one residual is a run whose context-dependent
    widths cancel exactly in its total; it would keep summed positions
    inside it, though none has been seen.
  - **Any other face** is answered word by word. Inside a word, the word
    so far is measured whole, so its kerning is the browser's own. At a
    space, the space's width is added. A word that reaches 32 units also
    restarts, but only between two ASCII units, so other text is always
    measured with its neighbours. A kern across a space or an ASCII
    restart is not seen: one kerning pair at one edge. A whole-prefix
    measure makes the same size of error at its own end, where it cannot
    see the kern to the next unit.

  On a 10 MiB log in a read-only editor (`make web-check`), a page-sized
  move spends about 1 ms measuring in JetBrains Mono and about 8 ms in
  the default face. Text that fails the whole-run check costs more: on a
  document of Japanese prose with punctuation, a page-sized move spends
  about 20 ms in either face.
- **Not on the web:** letter spacing (`spacing`) is not applied, and a
  measured text height is the font size.
- **Serving a font.** Put the file beside the page and pass its relative
  path. A face under the SIL Open Font License, JetBrains Mono among
  them, ships with its licence text (`demos/assets/JetBrainsMono-OFL.txt`
  for the copy in this repository). The fetch starts when
  `wlx_wasm_init` asks for it, after the module has loaded. A preload
  link in the page starts it with the page instead:

  ```html
  <link rel="preload" href="JetBrainsMono-Regular.ttf" as="fetch" crossorigin>
  ```

  `as="fetch"` is the form the host's request reuses; `as="font"`
  downloads the file a second time. On DevTools' Fast 3G profile, the
  check module's first frame came at 5.1 s without the link and 4.0 s
  with it.

### `wlx_wasm_texture_create` / `wlx_wasm_texture_destroy`

```c
static inline WLX_Texture wlx_wasm_texture_create(const uint8_t *rgba, int width, int height);
static inline void        wlx_wasm_texture_destroy(WLX_Texture tex);
```

Host-owned RGBA8 textures (the pixels are copied during the call; the handle
is opaque and nonzero). `draw_texture` multiplies each RGB channel of the
texture by the tint's (a white tint draws it unchanged) and applies the
tint's alpha on every draw.

### `WLX_WASM_TEXT_CACHE_CAP`, `WLX_WASM_TEXT_CACHE_PROBE_LIMIT`

```c
// #define WLX_WASM_TEXT_CACHE_CAP 2048        // before including the adapter
// #define WLX_WASM_TEXT_CACHE_PROBE_LIMIT 8
```

Size the web adapter's measurement cache.
- **What it answers:** whole-string measures (`measure_text`), when the
  same bytes were measured before in the
  same font, size and spacing. A frame that repeats an earlier one then
  makes no measuring call into the host.
- **What it leaves alone:** batched advances. The core keeps those per
  line.
- **The key:** font handle, size, spacing, length and a hash of the
  bytes. The bytes are not stored, so a hash collision is a false hit,
  as in the Raylib cache.
- **Its memory:** the default of 2048 entries takes 4096 slots of 40
  bytes (32 for the core index's slot, 8 for the measured size), about
  160 KiB of linear memory. The table is zero-initialised,
  so none of it adds to the module's size.
- **Lookups and eviction:** a lookup walks at most `PROBE_LIMIT` slots.
  A miss whose probe window is full evicts the entry used longest ago,
  counted in frames by the adapter's frame-time callback, which the core
  calls once per frame. So the strings a frame
  repeats survive a table filled by everything measured before it, such
  as the line numbers of a long document paged through.
- **`0`** compiles the cache out, and every measure crosses into the
  host.

The adapter clears the table itself when the core's text environment
changes: a style transform, or a content-scale change. The clear runs at
the next `wlx_process_wasm_input`. A content-scale change is sampled after
that call, so its clear lands one frame later. Canvas 2D widths are in
CSS pixels and do not depend on the pixel ratio, so that frame measures
the same. `make web-check` holds the host to it at ratios 1 and 2.

### `wlx_wasm_text_cache_clear`

```c
static inline void wlx_wasm_text_cache_clear(void);
```

Drop every cached measurement, in O(1): the entries carry a generation,
and this bumps it. Call it when text measures differently for a reason
the key does not carry. `wlx_context_init_wasm` calls it. The
`text_cache_*` perf counters are also reset, as on Raylib.

### `WLX_WASM_CLIPBOARD_MAX`, `WLX_RAYLIB_CLIPBOARD_MAX`, `WLX_SDL3_CLIPBOARD_MAX`

```c
// #define WLX_WASM_CLIPBOARD_MAX   (16u * 1024u * 1024u)   // before including the adapter
```

Soft upper bound (bytes, default 16 MiB on all three adapters) for the
adapter's clipboard transport buffer: the grow-and-reuse receive buffer on
WASM (the host copies into it and reports the byte count; the adapter grows
and re-fetches until the text provably fit), and the NUL-terminated send
buffer on Raylib / SDL3 (longer spans are truncated at a UTF-8 boundary).
Overridable before the adapter include. The page-pool allocator
(`WLX_Wasm_Pool`, `wlx_wasm_allocator`) is documented under
[WASM page-pool](#wasm-page-pool-wlx_wasm_pool-and-wlx_wasm_allocator) above.

---

## Performance Diagnostics

These APIs are available only when `WLX_PERF` is defined.

For the gallery benchmark protocol and output interpretation guide, see
[PERFORMANCE_DIAGNOSTICS.md](PERFORMANCE_DIAGNOSTICS.md).

### `WLX_Perf_Timestamp_Fn`

```c
typedef uint64_t (*WLX_Perf_Timestamp_Fn)(void *user);
```

Monotonic timestamp callback used by the core perf collector. Return values
are interpreted as nanoseconds.

### `WLX_Perf_Frame`

```c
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
```

Core frame snapshot published after each completed `wlx_end()`.

- `timings` stores nanosecond totals for `wlx_begin`, input, user build,
    `wlx_end`, range accumulation, offset lookup, dispatch, and backend callback
    time.
- `commands` stores the total command count, command-range count, and the
    `WLX_CMD_*` histogram.
- `text` stores the backend's text traffic (`measure_calls` / `measured_bytes`
    for every `measure_text` call, `advances_calls` /
    `advances_bytes` for every `measure_text_advances` fill, each counted where
    the core makes the call), plus emitted-text and fitted-run counters.
- `arena` stores per-arena count, capacity, high-water, grow-count, and byte
    usage snapshots.
- `allocator` stores the allocator traffic: `alloc_calls`, `calloc_calls`,
    `realloc_calls` and `free_calls`, plus the `alloc_bytes`, `calloc_bytes`
    and `realloc_bytes` totals.
- `state` stores the persistent storage held at frame end: state map
    `entries` and slot `capacity`, and the live `editor_indices` and
    `undo_journals` (a reclaimed widget's index or journal is retired in
    place for reuse and not counted).

Supporting core sub-structs:

- `WLX_Perf_Phase_Timings`
- `WLX_Perf_Command_Stats`
- `WLX_Perf_Text_Stats`
- `WLX_Perf_Arena_Stats`
- `WLX_Perf_Allocator_Stats`
- `WLX_Perf_State_Stats`

### `wlx_perf_set_timer`

```c
WLXDEF void wlx_perf_set_timer(WLX_Context *ctx, WLX_Perf_Timestamp_Fn timestamp_fn, void *user);
```

Install or replace the timestamp callback used for core timings.

`wlx_context_init_raylib()` and `wlx_context_init_sdl3()` install backend
timers automatically. `wlx_context_init_wasm()` installs a timer only when
`WLX_WASM_PERF_TIMESTAMP` is defined.

### `wlx_perf_get_last_frame`

```c
WLXDEF const WLX_Perf_Frame *wlx_perf_get_last_frame(const WLX_Context *ctx);
```

Return the last completed core perf snapshot. Read this after `wlx_end()`.

### `wlx_perf_reset`

```c
WLXDEF void wlx_perf_reset(WLX_Context *ctx);
```

Reset the perf collector state and discard previous snapshots. Useful before a
measured benchmark window.

### Backend snapshots

The backend adapters expose matching last-frame accessors.

Raylib:

```c
static inline const WLX_Perf_Raylib_Frame *wlx_perf_raylib_get_last_frame(void);
```

SDL3:

```c
static inline const WLX_Perf_SDL3_Frame *wlx_perf_sdl3_get_last_frame(void);
```

WASM:

```c
static inline const WLX_Perf_Wasm_Frame *wlx_perf_wasm_get_last_frame(void);
```

All three backend snapshot types share the same high-level shape:

- `frame_index`
- `timer_available`
- draw and measure counters for text, rectangles, rounded rectangles, circles,
    rings, lines, textures, scissor begin/end, geometry submits, and clip
    changes
- timing totals for backend text, text measure, geometry, scissor, texture,
    and present work

`WLX_Perf_SDL3_Frame` adds SDL3-specific counters for TTF size queries, text
surface renders, renderer text-engine activity, font-variant lookups and
lifecycle events, retained `TTF_Text` cache lookups/probe steps/hits/misses/
creates/destroys/evictions/collision-rejections/heap allocations and frees/color
mutations and skips/variant-invalidation evictions/fallback resolutions,
texture creation and destruction, render calls, clip changes, blend-mode
changes, font-size changes, and font char-spacing changes.

`WLX_Perf_Raylib_Frame` and `WLX_Perf_Wasm_Frame` add their measurement
cache's lookups, hits, misses, evictions and collision rejections
(`text_cache_*`).
