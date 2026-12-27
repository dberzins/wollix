// test_main.c - entry point for wollix.h test suite
// Single-TU build: all test files are #included here.

#define WLX_DEBUG
// The span-colour contract check counts instead of aborting, so the suite
// can exercise the release clamp and pin that the check fired.
static int test_span_assert_hits = 0;
#define WLX_TEXT_SPAN_ASSERT(cond) do { if (!(cond)) test_span_assert_hits++; } while (0)
// Memory a test can run out of: a reallocation past the limit is refused.
#include <stdint.h>
#include <stdlib.h>
static size_t test_realloc_limit = SIZE_MAX;
static void *test_realloc(void *ptr, size_t size) {
    return size > test_realloc_limit ? NULL : realloc(ptr, size);
}
#define realloc test_realloc
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_editor.h"
// Included a second time on purpose: the implementation expands once per
// translation unit, so this adds nothing (it would not compile otherwise).
#include "wollix.h"

#include "tests.h"
#include "test_mock_backend.h"
#include "fixtures/recorder.h"
#include "fixtures/text.h"
#include "fixtures/editor.h"

// Test files (pure math - no backend needed)
#include "test_layout_math.c"
#include "test_slot_redistribute.c"
#include "test_color.c"
#include "test_utf8.c"
#include "test_grapheme.c"
#include "test_core_utils.c"
#include "test_sub_arena.c"

// Test files (need mock backend / WLX_Context)
#include "test_grid.c"
#include "test_interaction.c"
#include "test_scroll_panel.c"
#include "test_input.c"
#include "test_input_contract.c"
#include "test_input_selection.c"
#include "test_input_clipboard.c"
#include "test_input_modes.c"
#include "test_input_multiline.c"
#include "test_input_scroll.c"

// Inputbox single-line overflow: wrap is a multiline option (a non-multiline
// field builds one row), the row scrolls horizontally with caret-follow,
// drag auto-scroll and the horizontal wheel, and the view resets on blur.
#include "test_input_hscroll.c"
// Text-field scroll gestures: where a scrollbar thumb takes a press.
#include "test_text_gestures.c"
// Public reach: the entries a custom widget uses, called from a second
// translation unit (test_second_tu.c, linked beside this one).
#include "test_public_reach.c"
// The drawing functions an application calls between its widgets.
#include "test_app_drawing.c"
#include "test_text_overflow.c"
#include "test_frame_time.c"
// Frame demand: wlx_frame_delay and the frame requests - when the next frame
// is needed (input, a request, or a change in what was drawn).
#include "test_frame_demand.c"
#include "test_focus_release.c"
#include "test_cursor_shape.c"
#include "test_tab_traversal.c"
#include "test_modified_enter.c"
// Focus asked for from code: when it moves, who can ask, who comes first.
#include "test_focus_request.c"
// Scroll panels that follow the keyboard focus.
#include "test_follow_focus.c"
// The arrow keys in a marked container.
#include "test_arrow_nav.c"
// What wlx_feedback reports, and what it does not.
#include "test_feedback.c"
#include "test_stepper.c"
#include "test_input_claims.c"
#include "test_content_axis.c"
#include "test_content_fit.c"
#include "test_child_report.c"
#include "test_overlay.c"
#include "test_dropdown.c"
#include "test_tooltip.c"
#include "test_menu.c"
#include "test_auto_layout.c"

// fuzz + edge cases
#include "test_fuzz.c"
#include "test_edge_cases.c"

// compound widgets
#include "test_split.c"
#include "test_panel.c"

// opacity
#include "test_opacity_stack.c"

// rounding, separator, layout background
#include "test_rounding.c"

// The value widgets: slider, progress, toggle, radio
#include "test_value_widgets.c"

// Circle/ring dispatch routing
#include "test_circle_dispatch.c"

// Draw command replay tests
#include "test_cmd_replay.c"

// Opt-in layout clip (scissor recording, panel-clip parity, balanced
// nesting)
#include "test_layout_clip.c"

// Slot and grid cell decoration / style overrides
#include "test_slot_style.c"

// wlx_slot_rect and wlx_rect_divide
#include "test_slot_rect.c"

// Per-side border colors and widths: resolver sentinels + all_equal, per-side
// hover/disabled tint, and widget + container command-replay (incl. uniform
// no-regression for sharp and rounded borders).
#include "test_per_side_border.c"

// Option default and sentinel contract: explicit zero, unset inheritance,
// the signed-domain brightness sentinel, request tokens, and the v0.9
// enumerated default changes.
#include "test_sentinel.c"

// Interaction-aware containers (.interact / .interact_out / hover-variant
// chrome) and the per-call wlx_button hover override.
#include "test_interactive_container.c"

// Labels and wlx_widget over something that can be operated: who gets the
// pointer.
#include "test_decoration.c"

// WASM clipboard transport against a test-TU host (owns the wasm header's
// first include so its cap override applies)
#include "test_wasm_clipboard.c"

// WASM page-pool allocator
#include "test_wasm_pool.c"

// WASM frame scheduling: the adapter hands wlx_frame_delay to the host
#include "test_wasm_schedule.c"

// WASM shortcuts: the key an application keeps from the browser reaches the host
#include "test_wasm_shortcuts.c"

// WASM measurement cache: whole-string measures answered without the host
#include "fixtures/wasm_host.h"
#include "test_wasm_text_cache.c"
#include "test_cache_index.c"

// WASM fonts: the load call, the host's font count, the per-frame poll
#include "test_wasm_fonts.c"

// WASM binding: the core and the host forget what was pushed for the context before
#include "test_wasm_bind.c"

// The key queue every adapter feeds: the order of presses and text, once
#include "test_key_queue.c"

// dyn_offsets arena isolation
#include "test_dyn_offsets.c"

// Two-pass text layout regression (kerning mock)
#include "test_text_layout.c"
#include "test_text_probe.c"
#include "test_word_wrap.c"

// Text spacing opt-in API: default natural spacing and explicit propagation
#include "test_text_spacing.c"

// Widget wrapper contract: id stack balance and opacity/hover-brightness coverage
#include "test_widget_wrapper.c"

// Container Scope ID isolation and no-id collision regression
#include "test_container_scope.c"
#include "test_widget_id.c"
#include "test_state_evict.c"

// WLX_PERF instrumentation: disabled-build coverage plus guarded histogram,
// text counter, arena high-water and timer tests.
#include "test_perf.c"

// wlx_image scale modes, alignment anchors, src defaults, tint + opacity
#include "test_image.c"

// Image-capable wlx_button: text-only regression, image-only, image + text,
// placement, scale parity, empty fallbacks, opacity, hover, slot consumption
#include "test_button_image.c"

// Image-capable wlx_label: text-only regression (no chrome by default),
// image-only edge case, image + text, placement, scale parity with wlx_image,
// empty fallbacks, opacity, hover, slot consumption, non-interactive contract
#include "test_label_image.c"

// wlx_label .style aggregate intake and .vertical_metric centering basis.
#include "test_label_style.c"

// Image-capable wlx_checkbox texture mode: per-state src and tint, white
// default tint with opacity folding, both-textures-required activation,
// fallback to native when either state texture is missing, hover and
// check_color isolation, layout slot consumption.
#include "test_checkbox_texture.c"

// Inputbox inner icon: text-only regression, leading/trailing band placement,
// vertical centering independent of opt.content_align, default/explicit tint, and the
// narrow-field clamp guard.
#include "test_inputbox_icon.c"

// Content padding on wlx_label / wlx_button: default zero, uniform,
// asymmetric per-side, per-side override, theme opt-in via
// WLX_PADDING_USE_THEME, clamp on tight rect, chrome rect unchanged,
// hit-rect unchanged, image-only inset, image+text inset, slot+content
// padding composition.
#include "test_content_padding.c"

// Cross-widget invariants for the unified WLX_CONTENT_PADDING_FIELDS shape.
#include "test_padding_alignment.c"

// Inputbox per-side migration: visual stability, theme opt-in, clamp.
#include "test_inputbox_padding.c"

// Content padding on wlx_checkbox / wlx_radio / wlx_toggle / wlx_slider /
// wlx_progress: per-widget chrome shifts in unison with the resolved
// content_rect; hit-rect on checkbox keeps using wr when full_slot_hit is
// set; progress clamps track height to the inset rect.
#include "test_value_widget_padding.c"

// Disabled-state model: interaction gating, hover-tint suppression,
// brightness + opacity transforms, sentinel inheritance, theme defaults,
// back-compat default behaviour.
#include "test_disabled_state.c"

// Dashboard demo token model: surface ramp monotonicity, alpha ranges,
// required-role population, typography validity, strict 4px spacing, ascending
// radius, per-effect intent, and runtime font resolution for both modes.
#include "test_dashboard_tokens.c"

// Dashboard token -> WLX_Theme mapper: baseline color subset, widget overrides,
// sentinel resolution, font resolution, and dark/light divergence.
#include "test_dashboard_theme.c"

// Dashboard component pure helpers: responsive columns, table row geometry,
// ASCII uppercasing.
#include "test_dashboard_components.c"

// Dashboard visual-effect pure helpers: color interpolation, desaturation,
// frosted blur tint, glow ring alpha falloff.
#include "test_dashboard_effects.c"

// First-class glow/shadow decorations: fallback geometry/alpha + demo parity,
// numeric-knob resolution, zero-color sentinel, opacity premultiply, render
// order, and replay dispatch (software fallback vs native callback, immediate).
#include "test_glow_shadow.c"

#include "test_gradient.c"

// Absolute pixel corner radius (corner_radius): px->fraction helper math,
// size-invariance, precedence over roundness, off-by-default byte identity,
// clamp at min/2, and container decor resolution.
#include "test_corner_radius.c"

// A fill under an opaque border stops at the border's centre line: box,
// gradient, circle, toggle and slider tracks; translucent and thin borders
// keep the whole fill.
#include "test_fill_under_border.c"

// Checkbox, toggle and radio on one frame: the label wraps into the content
// height, the glyph follows alignment and shrinks in a short slot, the
// return says whether something changed.
#include "test_glyph_widgets.c"

// One owner for a widget's chrome box: the gradient and the corner radius
// reach every widget that draws one; a disabled fill survives a
// brightening theme.
#include "test_widget_chrome.c"

// One caret rule at a soft-wrap break for the wrapped textarea and editor:
// HOME/END, column-0 DOWN and clicks stay on the row they target.
#include "test_home_end_rows.c"

// Slice-only backend contract: readiness with only the slice text callbacks,
// deferred replay and immediate draws routed through draw_text_slice.
#include "test_slice_backend.c"

// List clipper virtualization: fixed-pitch range/positioning, virtualized
// visible-count, and variable-height range via item_offsets.
#include "test_list_clipper.c"

// Opt-in offscreen command culling: default-off parity, drop-outside/keep-inside,
// edge-touch, excluded text, and nested-clip intersection (superset safety).
#include "test_offscreen_cull.c"

// Windowed text-build entries: build-from-offset window/tail equivalence and
// non-wrap truncate-and-continue (per-record budget, tail skip, source tiling).
#include "test_editor_pipeline.c"

// wlx_editor windowed view: line index construction + guards, anchor clamp,
// wheel consume/leave rules, exact vertical thumb, window draw at the anchor.
#include "test_editor_view.c"

// wlx_editor caret/selection/hit-test: mouse caret in scrolled windows,
// multi-click, drag auto-scroll both axes, keyboard motion incl. sticky
// column and caret-coupled paging, caret-follow, strip press exclusion.
// Included after test_editor_view.c to reuse its ev_* fixture.
#include "test_editor_caret.c"

// wlx_editor editing: typing/Enter/Tab/Backspace/Delete incl. word variants,
// clipboard cut/copy/paste, length in/out contract, rebuild-on-edit,
// revision interplay, read-only rejection, next-tab-stop geometry.
#include "test_editor_edit.c"

// Text undo journal: per-widget recording through the shared edit
// primitives (entries, removed bytes, caret pairs), staleness guard,
// password/unfocused exclusions, entry and byte caps with eviction.
#include "test_text_undo.c"

// wlx_editor wrapped mode: band-wide rows, row-space scrolling, overflow
// probe, top/bottom clamps, thumb drag to end, mode toggles, gutter rows.
// Included after test_editor_view.c to reuse its ev_* fixture.
#include "test_editor_wrap.c"

// wlx_editor retained line geometry: replay equivalence vs the measuring
// build, edit/external/environment invalidation, key shifting, LRU bounds,
// zero-measure idle frames.
#include "test_editor_geom_cache.c"

// WLX_Backend v2 contract: instance pointer, v1 shim, style transform at
// the backend boundary. Reuses the mock backend and the geometry-cache
// editor fixture (gc_*), so it follows test_editor_geom_cache.c.
#include "test_backend_contract.c"

// measure_text_advances backend callback: records, caret x, hit tests,
// selection spans, and whole-frame draw commands identical with the
// callback present vs absent over a mixed corpus, both wrap modes.
#include "test_advances_parity.c"

// No-wrap windowed horizontal origin: seam agreement across caret /
// hit-test / selection / draw on budget-deep lines, origin hysteresis,
// stitching continuity, tab restart at the origin, END and far-offset
// editing, and line-start origins for near content.
#include "test_editor_windowed_origin.c"

// wlx_editor per-span colour: no-callback identity pins on the tab walk,
// pieces at stored advances, span-end clipping / snapping / progress, the
// colour treatment, visible-records-only queries, geometry and measure
// traffic identical with the hook on and off. Reuses the ev_*, ew_* and
// wo_* fixtures, so it follows test_editor_windowed_origin.c.
#include "test_editor_span_color.c"

// wlx_editor's surface for the application: the view report (.out_view)
// over the caret, the selection and the visible lines, and the request
// (.request) that sets the selection and brings a range into view, beside
// edits, gestures and compositions. Reuses ev_state, so it follows
// test_editor_view.c.
#include "test_editor_surface.c"

// wlx_editor per-span background (.span_back_color): the paint against the
// glyphs the text colour hook draws for the same hits, clusters, wrong
// answers, the draw order, the selection's rectangle, and a frame that is
// otherwise the one without it.
#include "test_editor_span_back.c"

// wlx_editor wrapped, lines far longer than the unwrapped limit and than one
// piece: typing, keys, clicks, jumps, compositions, marks and selections,
// judged by what is drawn.
#include "test_editor_long_lines.c"

// Composition input on the text widgets: the no-composition identity
// pins on the inputbox, textarea and editor (linear and wrapped), then the
// tentative span, its journal exclusion, the commit, the adopt-on-blur
// and the text-input-area contract. Self-contained fixture.
#include "test_ime.c"
// Multi-key op-sequence fuzz over the inputbox (plain and password), the
// textarea and the editor (wrap off and on): fixed seeds gate, with a
// coverage self-check; one time-seeded round per mode adds coverage.
#include "test_fuzz_text.c"
#include "test_opt_defaults_marker.c"
#include "test_option_copy.c"
// Contract errors: the handler, the record, the layout begin site, and the
// clamps each entry documents for release builds.
#include "test_error_surface.c"

// The WLX_DEBUG warning sink: the warn handler (before the first frame
// included), warn-once quiet when full, the duplicate-id check's stop.
#include "test_debug_sink.c"
#include "test_content_scale.c"

int main(int argc, char **argv) {
    tests_select_suites(argc, argv);
    RUN_SUITE(layout_math);
    RUN_SUITE(slot_redistribute);
    RUN_SUITE(color);
    RUN_SUITE(utf8);
    RUN_SUITE(grapheme);
    RUN_SUITE(core_utils);
    RUN_SUITE(sub_arena);
    RUN_SUITE(grid);
    RUN_SUITE(interaction);
    RUN_SUITE(scroll_panel);
    RUN_SUITE(input);
    RUN_SUITE(input_contract);
    RUN_SUITE(input_selection);
    RUN_SUITE(input_clipboard);
    RUN_SUITE(input_modes);
    RUN_SUITE(input_multiline);
    RUN_SUITE(input_scroll);
    RUN_SUITE(input_hscroll);
    RUN_SUITE(text_gestures);
    RUN_SUITE(public_reach);
    RUN_SUITE(app_drawing);
    RUN_SUITE(text_overflow);
    RUN_SUITE(auto_layout);
    RUN_SUITE(fuzz);
    RUN_SUITE(edge_cases);
    RUN_SUITE(split);
    RUN_SUITE(panel);
    RUN_SUITE(opacity_stack);
    RUN_SUITE(rounding);
    RUN_SUITE(value_widgets);
    RUN_SUITE(circle_dispatch);
    RUN_SUITE(cmd_replay);
    RUN_SUITE(layout_clip);
    RUN_SUITE(slot_style);
    RUN_SUITE(slot_rect);
    RUN_SUITE(per_side_border);
    RUN_SUITE(sentinel);
    RUN_SUITE(backend_contract);
    RUN_SUITE(interactive_container);
    RUN_SUITE(decoration);
    RUN_SUITE(wasm_clipboard);
    RUN_SUITE(wasm_pool);
    RUN_SUITE(wasm_schedule);
    RUN_SUITE(wasm_shortcuts);
    RUN_SUITE(wasm_text_cache);
    RUN_SUITE(cache_index);
    RUN_SUITE(wasm_fonts);
    RUN_SUITE(wasm_bind);
    RUN_SUITE(key_queue);
    RUN_SUITE(dyn_offsets);
    RUN_SUITE(text_layout);
    RUN_SUITE(text_probe);
    RUN_SUITE(word_wrap);
    RUN_SUITE(text_spacing);
    RUN_SUITE(widget_wrapper);
    RUN_SUITE(container_scope);
    RUN_SUITE(widget_id);
    RUN_SUITE(state_evict);
    RUN_SUITE(perf);
    RUN_SUITE(image);
    RUN_SUITE(button_image);
    RUN_SUITE(label_image);
    RUN_SUITE(label_style);
    RUN_SUITE(checkbox_texture);
    RUN_SUITE(inputbox_icon);
    RUN_SUITE(content_padding);
    RUN_SUITE(padding_alignment);
    RUN_SUITE(inputbox_padding);
    RUN_SUITE(value_widget_padding);
    RUN_SUITE(disabled_state);
    RUN_SUITE(dashboard_tokens);
    RUN_SUITE(dashboard_theme);
    RUN_SUITE(dashboard_components);
    RUN_SUITE(dashboard_effects);
    RUN_SUITE(glow_shadow);
    RUN_SUITE(gradient);
    RUN_SUITE(corner_radius);
    RUN_SUITE(fill_under_border);
    RUN_SUITE(glyph_widgets);
    RUN_SUITE(widget_chrome);
    RUN_SUITE(home_end_rows);
    RUN_SUITE(slice_backend);
    RUN_SUITE(list_clipper);
    RUN_SUITE(offscreen_cull);
    RUN_SUITE(editor_pipeline);
    RUN_SUITE(editor_view);
    RUN_SUITE(editor_caret);
    RUN_SUITE(editor_edit);
    RUN_SUITE(text_undo);
    RUN_SUITE(editor_wrap);
    RUN_SUITE(editor_geom_cache);
    RUN_SUITE(advances_parity);
    RUN_SUITE(editor_windowed_origin);
    RUN_SUITE(editor_span_color);
    RUN_SUITE(editor_surface);
    RUN_SUITE(editor_span_back);
    RUN_SUITE(editor_long_lines);
    RUN_SUITE(ime);
    RUN_SUITE(fuzz_text);
    RUN_SUITE(frame_time);
    RUN_SUITE(frame_demand);
    RUN_SUITE(focus_release);
    RUN_SUITE(cursor_shape);
    RUN_SUITE(tab_traversal);
    RUN_SUITE(modified_enter);
    RUN_SUITE(focus_request);
    RUN_SUITE(follow_focus);
    RUN_SUITE(arrow_nav);
    RUN_SUITE(feedback);
    RUN_SUITE(stepper);
    RUN_SUITE(input_claims);
    RUN_SUITE(content_axis);
    RUN_SUITE(content_fit);
    RUN_SUITE(child_report);
    RUN_SUITE(overlay);
    RUN_SUITE(dropdown);
    RUN_SUITE(tooltip);
    RUN_SUITE(menu);
    RUN_SUITE(opt_defaults_marker);
    RUN_SUITE(option_copy);
    RUN_SUITE(error_surface);
    RUN_SUITE(debug_sink);
    RUN_SUITE(content_scale);
    return test_summary();
}
