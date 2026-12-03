// test_text_probe.c - display text measured by bisection: a record or
// wrapped row answered from a few prefix measures instead of one per unit,
// and the midpoint hit test bisected the same way. Each is held to the unit
// walk it stands in for, field for field, over generated text; the traffic
// tests pin how many measures a frame makes.
// Included from test_main.c (single TU build).

// ============================================================================
// Fixtures
// ============================================================================

// Counting measure. Kind 0 is the mock's even advance; kind 1 gives each
// byte its own advance, so a prefix's width depends on its bytes; kind 2
// adds a negative-capable tracking per byte (i is 1 px, everything else 10
// px), so under negative spacing a prefix can shrink. The height follows
// the prefix length, so a record shows which prefix answered it.
static int tp_calls;
static int tp_kind;
static void tp_measure(const char *t, size_t n, WLX_Text_Style st, float *w, float *h, void *u) {
    (void)u;
    tp_calls++;
    int fs = st.font_size > 0 ? st.font_size : 10;
    float x = 0.0f;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)t[i];
        if (tp_kind == 0) x += (float)fs * 0.5f;
        else if (tp_kind == 1) x += (float)(c % 5 + 2) * (float)fs * 0.25f;
        else x += (c == 'i' ? 1.0f : 10.0f) + (float)st.spacing;
    }
    if (w) *w = x;
    if (h) *h = (float)fs + (float)(n % 3);
}

static uint32_t tp_seed;
static uint32_t tp_rand(void) {
    tp_seed ^= tp_seed << 13;
    tp_seed ^= tp_seed >> 17;
    tp_seed ^= tp_seed << 5;
    return tp_seed;
}

// Generated text: words, single and double spaces, two-byte, combining and
// three-byte units, and optionally both separators and a rare tab.
static size_t tp_text(char *out, size_t cap, bool separators_and_tabs) {
    static const char *const tokens[] = {
        "a", "bb", "ccc", "dddddd", " ", " ", "  ", "\xc3\xa9", "e\xcc\x81",
        "\xe4\xb8\xad", "\n", "\r\n", "\t",
    };
    size_t token_count = sizeof tokens / sizeof tokens[0];
    size_t len = 0;
    size_t target = tp_rand() % cap;
    while (len < target) {
        size_t k = tp_rand() % token_count;
        if (k >= 10 && !separators_and_tabs) continue;
        if (k == token_count - 1 && tp_rand() % 4 != 0) continue;   // tabs stay rare
        size_t tl = strlen(tokens[k]);
        if (len + tl >= cap) break;
        memcpy(out + len, tokens[k], tl);
        len += tl;
    }
    out[len] = '\0';
    return len;
}

static bool tp_same_scan(bool a_have, const WLX_Text_Scan *a, bool b_have, const WLX_Text_Scan *b) {
    if (a_have != b_have) return false;
    if (!a_have) return true;
    return a->visible_start == b->visible_start && a->visible_end == b->visible_end
        && a->measured_w == b->measured_w && a->measured_h == b->measured_h
        && a->units == b->units && a->ink_w == b->ink_w
        && a->overflowed == b->overflowed && a->cut == b->cut;
}

static int tp_log2_chunk(void) {
    int bits = 0;
    while ((1u << bits) < (unsigned)WLX_TEXT_PROBE_CHUNK) bits++;
    return bits;
}

// ============================================================================
// The probe against the unit walk
// ============================================================================

// Every record and wrapped row of generated text, scanned row after row as
// a build would: the probe answers what the walk does, field for field,
// under both fit rules, both whitespace modes, unit budgets from none to
// ample, widths from negative to NaN, records longer than a stretch, and
// rows that start mid-line. It answers every scan but those on a line with
// a tab, which it leaves to the walk.
TEST(text_probe_matches_the_unit_walk) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    ctx.backend.measure_text = tp_measure;
    static char text[2048];
    // Automatic: MSVC takes NAN in no static initializer.
    const float widths[] = { -5.0f, 0.0f, 3.0f, 7.5f, 16.0f, 41.0f, 100.0f, 333.0f, 5000.0f, NAN };
    static const size_t caps[] = { 0, 1, 2, 7, 64, 129, 300, 100000 };
    int scans = 0, answered = 0, mismatched = 0, cuts = 0, hangs = 0, alone = 0, long_rows = 0;
    tp_seed = 0x2545F491u;
    for (int c = 0; c < 1200; c++) {
        // Every eighth case is one long line without tabs, mostly wide and
        // with an ample budget, so records run past a stretch and overflow
        // in a later one.
        bool long_line = c % 8 == 0;
        size_t len = tp_text(text, long_line ? sizeof text : 260, !long_line);
        tp_kind = c % 2;
        float width = widths[tp_rand() % 10];
        size_t cap = caps[tp_rand() % 8];
        if (long_line && tp_rand() % 4 != 0) { width = 5000.0f; cap = 100000; }
        WLX_Text_Build_Inputs in = {
            .ctx = &ctx, .text = text, .length = len,
            .style = { .font_size = c % 3 == 0 ? 10 : 16, .spacing = c % 4 },
            .rect = { 0, 0, width, 50 },
            .mode = (WLX_Text_Build_Mode)(tp_rand() % 3),   // LINE, WRAP or WRAP_STRICT
            .line_h = 14.0f, .text_unit_cap = cap,
            .tab_advance = c % 5 == 0 ? 32.0f : 0.0f,
        };
        WLX_Text_Measure_Args m = wlx_text_measure_args(&in);
        size_t off = 0;
        size_t used = tp_rand() % 3;
        for (int row = 0; row < 80; row++) {
            WLX_Text_Build_Cursor wcur = { .text_unit_count = used, .line_first_tab = SIZE_MAX };
            WLX_Text_Scan ps = { .visible_start = off, .visible_end = off, .measured_h = in.line_h };
            WLX_Text_Scan ws = ps;
            size_t budget = used < in.text_unit_cap ? in.text_unit_cap - used : 0;
            bool have = false;
            bool ok = wlx_text_scan_probe(&in, &m, off, budget, &ps, &have);
            bool whave = wlx_text_scan_walk(&in, &wcur, off, &ws);
            scans++;
            if (ok) {
                answered++;
                if (!tp_same_scan(have, &ps, whave, &ws) || wcur.line_first_tab != SIZE_MAX) {
                    if (mismatched++ < 3) {
                        printf("    case %d row %d at %zu (wrap %d strict %d w %g cap %zu): "
                               "probe %d end %zu w %g h %g u %zu ink %g of %d cut %d, "
                               "walk %d end %zu w %g h %g u %zu ink %g of %d cut %d\n",
                               c, row, off, wlx_text_mode_wraps(in.mode), wlx_text_mode_strict_ws(in.mode), (double)in.rect.w, in.text_unit_cap,
                               have, ps.visible_end, (double)ps.measured_w, (double)ps.measured_h,
                               ps.units, (double)ps.ink_w, ps.overflowed, ps.cut,
                               whave, ws.visible_end, (double)ws.measured_w, (double)ws.measured_h,
                               ws.units, (double)ws.ink_w, ws.overflowed, ws.cut);
                    }
                }
                if (whave && ws.cut) cuts++;
                if (whave && in.mode == WLX_TEXT_BUILD_WRAP && ws.measured_w > in.rect.w && ws.units > 1) hangs++;
                if (whave && ws.units == 1 && ws.measured_w > in.rect.w) alone++;
                if (whave && ws.units > (size_t)WLX_TEXT_PROBE_CHUNK) long_rows++;
            }
            size_t next = whave ? ws.visible_end : off;
            size_t sep_end = 0;
            if (next < len && wlx_text_newline_at(text, len, next, &sep_end)) next = sep_end;
            if (next == off || next >= len) break;
            off = next;
            used = 0;
        }
    }
    ASSERT_EQ_INT(0, mismatched);
    ASSERT_TRUE(answered * 10 >= scans * 8);
    // The generator reaches every arm of the fit rule.
    ASSERT_TRUE(cuts > 100);
    ASSERT_TRUE(hangs > 20);
    ASSERT_TRUE(alone > 100);
    ASSERT_TRUE(long_rows > 5);
    wlx_context_destroy(&ctx);
}

// Under negative tracking a prefix can shrink, so the units that fit are
// not a prefix of the record and bisection would answer wrongly: "mmm"
// is 21 px at spacing -3, and each i after it takes 2 px off. The walk
// ends the record at 15 px after "mm"; the probe, which the build does not
// use here, would take all eleven units on the strength of the last
// prefix. The measuring scan keeps the walk's answer.
TEST(text_probe_leaves_negative_tracking_to_the_walk) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    ctx.backend.measure_text = tp_measure;
    tp_kind = 2;
    const char *text = "mmmiiiiiiii";
    WLX_Text_Build_Inputs in = {
        .ctx = &ctx, .text = text, .length = strlen(text),
        .style = { .font_size = 10, .spacing = -3 },
        .rect = { 0, 0, 15.0f, 50 }, .line_h = 14.0f, .text_unit_cap = 1000,
    };
    WLX_Text_Build_Cursor cur = { .line_first_tab = SIZE_MAX };
    WLX_Text_Scan scan;
    ASSERT_TRUE(wlx_text_scan_measure(&in, &cur, 0, &scan));
    ASSERT_EQ_INT(2, (int)scan.units);
    ASSERT_EQ_F(14.0f, scan.measured_w, 0.0f);

    WLX_Text_Measure_Args m = wlx_text_measure_args(&in);
    WLX_Text_Scan ps = { .measured_h = in.line_h };
    bool have = false;
    ASSERT_TRUE(wlx_text_scan_probe(&in, &m, 0, 1000, &ps, &have));
    ASSERT_EQ_INT(11, (int)ps.units);
    wlx_context_destroy(&ctx);
}

// The bisected hit test answers what the midpoint walk does, at random x
// and on every midpoint exactly (the rule is strict: a point on a midpoint
// belongs to the unit after it), on records that start mid-line, run past
// a stretch, or hold tabs that expand.
TEST(text_probe_hit_test_matches_the_unit_walk) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    ctx.backend.measure_text = tp_measure;
    static char text[1024];
    int checks = 0, mismatched = 0, ties = 0;
    tp_seed = 0x9E3779B9u;
    for (int c = 0; c < 400; c++) {
        size_t len = tp_text(text, c % 6 == 0 ? sizeof text : 200, false);
        if (c % 2 == 0) {
            // Tabs inside the record, expanded on every fourth case.
            for (size_t i = 0; i < len; i += 37) if (text[i] == ' ') text[i] = '\t';
        }
        if (len == 0) continue;
        tp_kind = c % 2;
        WLX_Text_Style st = { .font_size = c % 3 == 0 ? 10 : 16, .spacing = c % 3 };
        WLX_Text_Measure_Args m = { &ctx, text, len, st, c % 4 == 0 ? 32.0f : 0.0f, 0.0f };
        // Unit boundaries, then a record between two of them.
        size_t bounds[1100];
        size_t nb = 0;
        for (size_t p = 0; p < len && nb < 1099; p = wlx_text_unit_next(text, len, p)) bounds[nb++] = p;
        bounds[nb++] = len;
        size_t a = bounds[tp_rand() % nb];
        size_t b = bounds[tp_rand() % nb];
        if (a > b) { size_t t = a; a = b; b = t; }
        WLX_Text_Line_Record line = { .visible_start = a, .visible_end = b };
        float origin = (c % 2) ? 12.5f : 0.0f;
        float end_w = 0.0f;
        ASSERT_TRUE(wlx_text_record_x_at(&m, NULL, a, b, &end_w));
        for (int k = 0; k < 24; k++) {
            float x;
            if (k % 3 == 0 && b > a) {
                // A midpoint exactly.
                size_t u = 0, pos = a, prev = a;
                size_t target = tp_rand() % 64;
                while (pos < b && u <= target) { prev = pos; pos = wlx_text_unit_next(text, len, pos); u++; }
                if (pos > b) pos = b;
                float p0 = 0.0f, p1 = 0.0f;
                ASSERT_TRUE(wlx_text_record_x_at(&m, NULL, a, prev, &p0));
                ASSERT_TRUE(wlx_text_record_x_at(&m, NULL, a, pos, &p1));
                x = origin + (p0 + p1) * 0.5f;
                ties++;
            } else {
                x = origin - 20.0f + (float)(tp_rand() % 1000) / 1000.0f * (end_w + 60.0f);
            }
            size_t walk = wlx_text_record_offset_walk(&m, &line, origin, x);
            size_t off = (size_t)-1;
            ASSERT_TRUE(wlx_text_record_offset_bisect(&m, &line, origin, x, &off));
            checks++;
            if (off != walk && mismatched++ < 3)
                printf("    case %d [%zu,%zu) x %g: bisect %zu walk %zu\n", c, a, b, (double)x, off, walk);
        }
    }
    ASSERT_EQ_INT(0, mismatched);
    ASSERT_TRUE(checks > 8000);
    ASSERT_TRUE(ties > 2000);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Measure traffic
// ============================================================================

static char tp_text40[41], tp_text400[401], tp_text200[256];
static int tp_draws;
static void tp_count_draw(const char *t, size_t n, float x, float y, WLX_Text_Style s, void *u) {
    (void)t; (void)n; (void)x; (void)y; (void)s; (void)u;
    tp_draws++;
}

static void tp_traffic_ctx(WLX_Context *ctx) {
    test_ctx_init(ctx, 800, 600);
    ctx->backend.measure_text = tp_measure;
    ctx->backend.draw_text = tp_count_draw;
    tp_kind = 0;
    for (int i = 0; i < 40; i++) tp_text40[i] = "abcd efgh"[i % 9];
    for (int i = 0; i < 400; i++) tp_text400[i] = "lorem ipsum dolor "[i % 18];
    memset(tp_text200, 0, sizeof tp_text200);
    for (int i = 0; i < 200; i++) tp_text200[i] = "abcdefghij"[i % 10];
}

// A column of the given width beside a filler, holding one label.
static void tp_label_frame(WLX_Context *ctx, float column, const char *text, bool wrap) {
    tp_calls = 0;
    tp_draws = 0;
    test_frame_begin(ctx, -5, -5, false, false);
    wlx_layout_begin_s(ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_PX(column), WLX_SLOT_FLEX(1)), .padding = 0);
    wlx_label(ctx, text, .wrap = wrap);
    wlx_label(ctx, "");
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// A 40-character label that fits its 400 px column (320 px at 8 px a
// character) measures its record once, and the line height once (a
// space): two calls a frame, where every unit prefix used to be measured
// (41).
TEST(text_probe_label_that_fits_measures_once) {
    WLX_Context ctx;
    tp_traffic_ctx(&ctx);
    for (int f = 0; f < 3; f++) tp_label_frame(&ctx, 400.0f, tp_text40, false);
    ASSERT_EQ_INT(1, tp_draws);
    ASSERT_EQ_INT(2, tp_calls);
    wlx_context_destroy(&ctx);
}

// A 400-character label wrapped at 300 px (12 rows at 8 px a character)
// measures each row's stretch, bisects it, then its break and ink extent:
// at most log2(stretch) + 3 a row, plus the line height. Per-unit
// measuring made 423 calls.
TEST(text_probe_wrapped_label_measures_log_per_row) {
    WLX_Context ctx;
    tp_traffic_ctx(&ctx);
    for (int f = 0; f < 3; f++) tp_label_frame(&ctx, 300.0f, tp_text400, true);
    ASSERT_EQ_INT(12, tp_draws);
    ASSERT_TRUE(tp_calls <= tp_draws * (tp_log2_chunk() + 3) + 1);
    wlx_context_destroy(&ctx);
}

// The same label unwrapped is one record cut at the width: a stretch,
// its bisection and the line height. Per-unit measuring made 39 calls.
TEST(text_probe_unwrapped_label_bisects_its_cut) {
    WLX_Context ctx;
    tp_traffic_ctx(&ctx);
    for (int f = 0; f < 3; f++) tp_label_frame(&ctx, 300.0f, tp_text400, false);
    ASSERT_EQ_INT(1, tp_draws);
    ASSERT_TRUE(tp_calls <= tp_log2_chunk() + 2);
    wlx_context_destroy(&ctx);
}

// An inputbox in a 30 px row, its 200 characters wider than the 800 px
// field.
static int tp_inputbox_frame(WLX_Context *ctx, int mx, bool down, bool pressed) {
    tp_calls = 0;
    test_frame_begin(ctx, mx, 10, down, pressed);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_FLEX(1)), .padding = 0);
    wlx_inputbox(ctx, "", tp_text200, sizeof tp_text200);
    wlx_label(ctx, "");
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return tp_calls;
}

// Unfocused, the field measures its record by bisection (per-unit: 204
// calls a frame). Dragged, its hit test bisects the record too: a drag
// frame costs the focused field's frame plus the hit test, two prefixes
// for the stretch and two a step (per-unit: 79 more).
TEST(text_probe_inputbox_frame_and_drag_bisect) {
    WLX_Context ctx;
    tp_traffic_ctx(&ctx);
    for (int f = 0; f < 3; f++) tp_inputbox_frame(&ctx, -5, false, false);
    ASSERT_TRUE(tp_inputbox_frame(&ctx, -5, false, false) <= tp_log2_chunk() + 2);
    for (int f = 0; f < 3; f++) tp_inputbox_frame(&ctx, 700, false, false);
    tp_inputbox_frame(&ctx, 700, true, true);
    int drag = tp_inputbox_frame(&ctx, 650, true, false);
    tp_inputbox_frame(&ctx, 650, false, false);
    int rest = tp_inputbox_frame(&ctx, 650, false, false);
    ASSERT_TRUE(drag > rest);
    ASSERT_TRUE(drag - rest <= 2 * (tp_log2_chunk() + 1));
    wlx_context_destroy(&ctx);
}

SUITE(text_probe) {
    RUN_TEST(text_probe_matches_the_unit_walk);
    RUN_TEST(text_probe_leaves_negative_tracking_to_the_walk);
    RUN_TEST(text_probe_hit_test_matches_the_unit_walk);
    RUN_TEST(text_probe_label_that_fits_measures_once);
    RUN_TEST(text_probe_wrapped_label_measures_log_per_row);
    RUN_TEST(text_probe_unwrapped_label_bisects_its_cut);
    RUN_TEST(text_probe_inputbox_frame_and_drag_bisect);
}
