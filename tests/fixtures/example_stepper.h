// The example under "Minimal example: a list and a number" in docs/WIDGETS.md,
// word for word: make docs-check compares the two, and test_stepper.c runs this
// one.

typedef struct {
    int volume;     // 0 to 100
    int scale;      // an entry of scales
} Settings;

// Returns true when a setting has changed and is to be saved.
bool settings_page(WLX_Context *ctx, Settings *s) {
    static const char *const scales[] = { "Auto", "1x", "2x", "4x" };
    bool changed = false;
    wlx_layout_begin(ctx, 2, WLX_VERT, .arrow_nav = true);
        changed |= wlx_stepper_int(ctx, "Volume", &s->volume, .step = 10);
        changed |= wlx_stepper(ctx, "Scale", &s->scale, scales, 4);
    wlx_layout_end(ctx);
    return changed;
}
