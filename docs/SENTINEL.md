# Sentinel Resolution

How wollix decides whether an option field was set by the caller or should
fall back to the theme, the parent, or a widget default.

---

## Background

Widgets take C11 designated initializers. Each option macro installs the
struct's defaults first and the caller's designators override them:

```c
wlx_button(ctx, "OK", .font_size = 24);
// every other field carries the default the macro installed
```

The challenge is that `0` is a valid explicit value for many fields ("no
border", "sharp corners", "no hover effect"). Two rules decide, per field,
what omission means and what `0` means. A designator follows the
same rule in every option struct that declares it.

In `wollix.h` and `wollix_editor.h`, each option field's comment opens
with its rule: `[Z]`, `[U]`, `[U signed]`, `[gap]`, `[0 unset]` or
`[literal]`, as the sections below define them. A group field whose rule
differs in one struct names it (`[literal; U in WLX_Panel_Opt]`).
`make docs-check` requires the tag on every field and holds it to the
value the defaults install: `WLX_UNSET` for the Rule U tags, zero for
`[Z]` and `[gap]`.

---

## Rule Z: zero is unset

Used only where zero can never be a meaningful explicit value. The macro
installs `0` / `{0}`; the resolver replaces it.

| Field family | Unset value | Resolves to |
|---|---|---|
| colors (`back_color`, `border_color`, `front_color`, ...) | `{0,0,0,0}` | theme color (`wlx_color_is_zero`); transparent black is not expressible |
| `font` | `WLX_FONT_DEFAULT` (`0`) | theme font |
| `font_size`, `track_height`, `thumb_width`, `step`, `row_height`, `max_list_height`, `title_font_size`, `title_height`, `capacity` | `0` (checked `<= 0`) | theme value or widget constant |
| `shadow_blur`, `shadow_layers`, `glow_spread`, `glow_rings` | `0` | theme defaults (a `{0}` shadow/glow color disables the effect) |
| `corner_radius` | `0` | pixel-radius mode off; `roundness` drives rounding |
| `rounded_corners` | `0` | all corners |
| `min_width`, `min_height`, `max_width`, `max_height` | `0` | unconstrained |
| pointers and ids (`id`, `out_focused`, `out_view`, `request`, `interact_out`, textures) | `NULL` / `{0}` | none |

For multi-level color fallbacks use `wlx_color_or(a, b)`: `a` if non-zero,
otherwise `b`.

---

## Rule U: `WLX_UNSET` is unset

Used for every numeric field where zero is a meaningful explicit value.
The macro installs `WLX_UNSET` (`-1`, which converts to `int` and `float`
fields alike); the resolver replaces it with the field's documented
fallback and passes every value `>= 0` through unchanged. Writing
`WLX_UNSET` explicitly means the same as omitting the field. A NaN is not
`>= 0`, so it reads as unset too and takes the fallback.

| Field | Resolves to | Zero means |
|---|---|---|
| `border_width` (widgets, panel) | theme `border_width` | no border |
| `border_width_top/right/bottom/left` | the uniform `border_width` | no border on that side |
| `roundness` (widgets, panel) | theme value | sharp corners |
| `ring_border_width` (radio), `list_border_width` (dropdown, menu button) | widget-specific theme cascade | no border |
| `scrollbar_width` | theme `scrollbar.width` | no scrollbar |
| `opacity` | `1.0` (opaque) | fully transparent |
| `width`, `height` | the slot's size | zero-sized |
| `menu` `width` | 180 px | zero-width list |
| `list_width` (menu button) | the face's resolved width | zero-width list |
| `pos` | the next sequential slot | slot 0 |
| `padding_top/right/bottom/left` (slot inset) | the uniform slot `padding` | no inset on that side |
| `content_padding` (uniform) | `0` on leaf widgets; the compound widget's own default (inputbox and editor 10, split 4, panel 2, tooltip 6) | no inset |
| `content_padding_top/right/bottom/left` | the resolved uniform | no inset on that side |
| `image_text_gap`, `item_padding`, `delay` | widget constants | zero gap / inset / delay |
| container `gap` (layouts, grids, overlay, split, panel) | `0` | no spacing |
| `hover_brightness`, `thumb_hover_brightness`, `scrollbar_hover_brightness`, theme `disabled_brightness` | theme `hover_brightness` (thumb: half of it; disabled: no shift) | no hover / disabled shift |

**Signed-domain note.** Brightness shifts are the one Rule U family whose
values may be negative (the light theme darkens on hover with `-0.08f`).
Their domain is `-1 < b <= 1`: `-1.0f` is the sentinel and everything above
it, negative included, is explicit. Anything at or below `-1.0f` resolves
as unset.

```c
wlx_label(ctx, "Hello");                     // border_width = theme value
wlx_label(ctx, "Hello", .border_width = 0);  // no border
wlx_label(ctx, "Hello", .border_width = 2);  // 2px border
wlx_slider(ctx, "Vol", &v, .hover_brightness = 0.0f);   // no hover effect
wlx_slider(ctx, "Vol", &v, .hover_brightness = -0.1f);  // darken on hover
```

**Five fields read 0 as unset too.** None of them has a usable literal
zero, so `0` and `WLX_UNSET` both take the default:

| Field | `0` or unset resolves to | Why zero is not literal |
|---|---|---|
| `rounded_segments` (widgets, panel and every container) | the theme's segment count | no backend draws a zero-segment corner |
| `wheel_scroll_speed` (scroll panel) | 20 px per wheel notch | a zero speed would swallow the wheel event, and the panel behind would not scroll either |
| `tab_columns` (editor) | 4 columns | a zero-width tab stop has no position to advance to |
| scroll panel `roundness`, `rounded_segments` | ignored: the fill is square | the panel's scissor is rectangular; `corner_radius` still rounds the fill |

---

## Literal defaults

Every other field has no unset state: the macro installs its documented
value and the widget uses it as written. This covers `span` (1; a span of
0 takes one slot), `wrap`,
`show_value`, `show_scrollbar`, `follow_focus` (true), `thickness`,
`max_value`, tooltip `offset_x` / `offset_y`, `texture_scale`,
`image_placement`, `orient`, `vertical_metric`, `clip`, the align fields,
panel `title_align` (`WLX_CENTER`; an explicit `WLX_ALIGN_NONE` is honoured)
and the split sizes (`first_size = WLX_SLOT_PX(280)`, `second_size` and
`fill_size = WLX_SLOT_FLEX(1)`; an explicit `WLX_SLOT_AUTO` is honoured).

**Container chrome is literal on purpose.** `WLX_Layout_Opt`,
`WLX_Grid_Opt`, `WLX_Grid_Auto_Opt` and `WLX_Slot_Style_Opt` have no theme
chrome: their `border_width` and `roundness` default to `0` and are used
as literal values, because a layout is invisible unless the caller
decorates it (`rounded_segments` reads `0` as the theme's count, as
everywhere). `wlx_panel_begin` is a widget with theme chrome and follows
Rule U for `border_width` and `roundness`.

**Container gaps follow Rule U with unset = 0.** A gap is a non-negative
spacing on every container (layouts, grids, the overlay body, the split and
the panel): `0` and any value above it are used as written, and a negative
value (`WLX_UNSET`, a computed gap that went below zero)
reads as `0`, silently, as the other non-negative Rule U fields do.

```c
wlx_layout_begin(ctx, 3, WLX_VERT, .roundness = 0.3f, .back_color = bg);
// roundness = 0.3f exactly, not inherited from theme
```

---

## Zero is not the defaults: the `from_defaults` marker

Because the defaults are non-zero (`span = 1`, `wrap`, `WLX_UNSET` on every
Rule U field), a zero-initialised option struct is not "all defaults": it
carries zeros where the rules above expect a sentinel or a literal. This is
the one mistake the option macros cannot make and a struct built by hand
can, in C (`WLX_Button_Opt o = {0};`) and in C++ (`WLX_Button_Opt o{};` or
a C++20 designated initialiser, which zeroes every field it does not name).

Every option struct therefore ends with `bool from_defaults`, set to `true`
by its `wlx_default_<x>_opt` macro and so by `wlx_<x>_opt_defaults()` and by
every copy of a struct built from either. Under `WLX_DEBUG`, a struct that
reaches a widget entry with the flag clear warns once per call site through
the debug warning callback, naming the entry and the defaults function to
start from; release builds never read the flag. The flag is public: setting
it by hand silences the warning for a struct assembled field by field.
Three option structs have no non-zero default at all (`WLX_Menu_Item_Opt`,
`WLX_List_Clipper_Opt`, `WLX_Split_Next_Opt`); they carry the field like
every other but their entries do not check it, since a zeroed struct is
their defaults.

```c
WLX_Button_Opt o = wlx_button_opt_defaults();   // from_defaults = true
o.content_align = WLX_CENTER;
wlx_button_impl(ctx, "OK", o, __FILE__, __LINE__);
```

---

## Request tokens

Two negative constants are explicit values that request a behaviour. They
are not unset markers and never appear in a default macro.

| Token | Where | Meaning |
|---|---|---|
| `WLX_PADDING_USE_THEME` (`-2.0f`) | uniform `content_padding` | resolve all still-unset sides to the theme's `padding` knob (0 in the three bundled presets, so the token pads only under a theme that sets it) |
| `WLX_SCROLL_AUTO_HEIGHT` (`-1.0f`) | the `content_height` argument of `wlx_scroll_panel_begin` | measure the content during the frame |

---

## Resolver helpers

| Situation | Helper |
|---|---|
| Rule U field with a non-negative domain (`border_width`, `roundness`, `opacity`, `content_padding`, `scrollbar_width`, ...) | `wlx_is_negative_unset(x)` (`!(x >= 0)`: negative or NaN) |
| Rule U field with a signed domain (the four brightness fields) | `wlx_is_float_unset(x)` (`x <= -1.0f`) |
| Rule Z color | `wlx_color_is_zero(c)`, `wlx_color_or(a, b)` |
| Content padding with a widget default | `WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, widget_default)`; leaf widgets use `WLX_RESOLVE_CONTENT_PADDING(ctx, opt)`. Both exist only in the file that defines `WOLLIX_IMPLEMENTATION` |

Callers who need a struct's defaults as a value (to assign fields instead
of writing designators) take `wlx_<widget>_opt_defaults()`, which returns
exactly what the macro installs.
