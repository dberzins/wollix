# Demo Index

Each `.c` file is a self-contained program that demonstrates one or more
library features. Build every demo with `make` from the repository root, or
one by name with `make <demo-name>` (e.g. `make button`); see the main
README for the full target list.

---

## Widget demos

| Demo | Description |
|------|-------------|
| [button.c](button.c) | Basic button click handling with `slot_align`, `back_color`, and `content_align` |
| [text.c](text.c) | `wlx_label` with every `WLX_Align` value, `show_background` mode, and Unicode text |
| [checkbox.c](checkbox.c) | Six boolean toggles showing checkbox state management |
| [checkbox_tex.c](checkbox_tex.c) | Texture-based checkboxes with programmatically generated checked/unchecked icons |
| [input.c](input.c) | Multi-field form (username, password, email, phone, address, comments) with focus tracking |
| [editor.c](editor.c) | `wlx_editor` windowed text editor (`wollix_editor.h` extension): generated 100 KB and 10 MB documents plus file loading; `W` toggles wrap mode, `Ctrl+F` opens a find field and `Escape` returns to the text (`.take_focus`), `F3` goes to the next match or long line (`.request`), and a status line reads the caret and the visible lines (`.out_view`). The loop rests between frames (`wlx_raylib_wait_frame`); `F2` asks for every frame and shows the frame rate |
| [slider.c](slider.c) | Volume, brightness, RGB, and speed sliders with colored thumbs and a live color preview |
| [border_demo.c](border_demo.c) | Border system showcase covering labels, buttons, widgets, checkboxes, input boxes, sliders, and scroll panels |
| [scroll_panel.c](scroll_panel.c) | Scrollable list of 30 items using auto content height (`-1`), custom scrollbar colors |
| [image.c](image.c) | `wlx_image` scale modes (STRETCH/FIT/FILL/NONE), alignment anchors, and opacity-stack folding with procedurally-generated textures |
| [button_image.c](button_image.c) | Image-capable `wlx_button`: text-only, image-only, and image+text modes; four placements (LEFT/RIGHT/TOP/BOTTOM) and four scale modes |
| [label_image.c](label_image.c) | Image-capable `wlx_label`: four placements and four scale modes; documents the image-only label edge case |
| [popup.c](popup.c) | Overlay popups over a scrollable base: `wlx_dropdown`, `wlx_tooltip_for`, and `wlx_menu_button_begin` with one submenu level; the wheel stays on the pointer's layer and an outside press closes the popup without eating the click |
| [custom_widget.c](custom_widget.c) | Widgets built from the public pieces: a menu item and a stepper on `wlx_slot_rect`, `wlx_get_interaction` and the `wlx_draw_` functions, long names that end in `...`, `by_key`, `.out_focused`, and a Raylib render texture turned the right way up with `.flip_y` |
| [game_menu.c](game_menu.c) | A game's menus without a mouse: `.arrow_nav` on a column of buttons, on a scrolling grid of 60 levels that follows the focus, and around two steppers, a toggle and a dropdown; `.take_focus` for the button to come back to, a gamepad through `wlx_raylib_set_gamepad_nav`, switched off while the game runs, and two computed tones played from one place with `wlx_feedback` |

## Layout demos

| Demo | Description |
|------|-------------|
| [layout.c](layout.c) | Minimal layout nesting (VERT/HORZ) with `pos`, `span`, and `overflow` |
| [flex_demo.c](flex_demo.c) | Weight-based slot sizing — sidebar + content using `WLX_SLOT_PX`, `WLX_SLOT_AUTO`, and flex weights |
| [grid.c](grid.c) | Form-style 3×2 grid with label + input pairs using `wlx_grid_begin` |
| [grid_auto.c](grid_auto.c) | Auto-sizing grid with up to 200 dynamically filtered records |
| [variable_slots.c](variable_slots.c) | Mixed slot size types (`WLX_SLOT_PX`, `WLX_SLOT_AUTO`, `WLX_SLOT_PCT`) reacting to window resize |
| [minmax_demo.c](minmax_demo.c) | Min/max slot constraints with redistribution (the default) — resize the window to see clamping |
| [widget_size.c](widget_size.c) | Widget sizing with `span` and `height = -1` (fill parent) |

## Advanced demos

| Demo | Description |
|------|-------------|
| [dashboard/dashboard.c](dashboard/dashboard.c) | Primary showcase ("Mechanical Glass"): top bar + sidebar routing six persistent sections (Overview, Tokens, Components, Editor, Layouts, Theme Lab) on Raylib, SDL3, and bare WASM; uses the demo-local headers under `dashboard/`. The loop rests while nothing changes, and the metrics show what a frame costs in milliseconds instead of a frame rate |
| [demo.c](demo.c) | Full showcase (~580 lines): buttons, checkboxes, sliders, inputs, scroll panels, tabs, `wlx_push_id`/`wlx_pop_id` |
| [gallery.c](gallery.c) | Main cross-backend gallery source for Raylib, SDL3, and WASM, covering widgets, layouts, theming, borders, opacity, and newer controls. The loop rests while nothing changes on all three backends |
| [nested_panel.c](nested_panel.c) | Nested scroll panels — outer list with three inner scrollable panels containing sliders and toggles |
| [nest2_panel.c](nest2_panel.c) | Nested scroll panel variant — outer notes + inner panels with sliders and toggles |
| [opacity_demo.c](opacity_demo.c) | Per-widget opacity — side-by-side comparison of widgets at different transparency levels |
| [font_demo.c](font_demo.c) | Loading TTF fonts (DejaVu Sans, Mono, Bold), per-widget and theme-level font assignment |
| [theme_demo.c](theme_demo.c) | Runtime theme builder with built-in presets, editable custom theme fields, and live widget previews |
| [sdl3_demo.c](sdl3_demo.c) | SDL3 backend — same widgets (button, checkbox, slider) rendered via `wollix_sdl3.h` instead of Raylib |
| [disabled_demo.c](disabled_demo.c) | Enabled vs disabled side-by-side for all interactive widgets; switch dark/light/glass preset via radio group at the top |
| [frame_request.c](frame_request.c) | A loop that rests (`wlx_raylib_wait_frame`) and the two calls that wake it: a progress bar that asks for every frame while it runs (`wlx_request_frame`), a clock that asks for one frame a second (`wlx_request_frame_after`), and a count of the frames drawn in each second |

---

## Suggested reading order

1. **[layout.c](layout.c)** — understand layout nesting and slots
2. **[button.c](button.c)** — first interactive widget
3. **[slider.c](slider.c)** and **[input.c](input.c)** — stateful widgets
4. **[scroll_panel.c](scroll_panel.c)** — scrollable containers
5. **[demo.c](demo.c)** — everything together
