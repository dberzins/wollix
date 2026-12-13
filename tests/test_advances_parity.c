// test_advances_parity.c - measure_text_advances backend parity: window
// build records, caret x, hit-test offsets, selection spans, and whole-frame
// draw command streams must be identical with the callback present (chunked
// advances fills) and absent (per-unit prefix measuring) over a pinned
// corpus of ASCII, multibyte UTF-8, malformed bytes, tabs, and CRLF, in
// both wrap modes.
//
// Geometry model (mock backend): char width = font_size/2 = 5px at the
// fixture's font_size 10, line height = 10. The mock advances implement the
// same per-byte model, so any divergence is a defect in the batching walk
// (chunk splices, tab stops, unit policy), not in the model.

// ============================================================================
// Fixture: a context pair running identical frames, one per measure path
// ============================================================================

static unsigned long long ap_slice_calls;
static unsigned long long ap_adv_calls;

static void ap_measure_slice(const char *text, size_t len, WLX_Text_Style style,
                             float *out_w, float *out_h, void *user) {
    (void)user;
    (void)text;
    ap_slice_calls++;
    int fs = style.font_size > 0 ? style.font_size : 10;
    if (out_w) *out_w = (float)len * (float)fs * 0.5f;
    if (out_h) *out_h = (float)fs;
}

static size_t ap_measure_advances(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user) {
    (void)user;
    ap_adv_calls++;
    return mock_measure_text_advances(text, len, style, unit_ends, unit_count,
        out_advances, user);
}

typedef struct {
    WLX_Context fallback;  // per-unit prefix measuring only
    WLX_Context advances;  // + chunked advances callback
} AP_Pair;

static void ap_pair_init(AP_Pair *p, float w, float h) {
    test_ctx_init(&p->fallback, w, h);
    p->fallback.backend.measure_text = ap_measure_slice;
    test_ctx_init(&p->advances, w, h);
    p->advances.backend.measure_text = ap_measure_slice;
    p->advances.backend.measure_text_advances = ap_measure_advances;
    ap_slice_calls = 0;
    ap_adv_calls = 0;
}

static void ap_pair_destroy(AP_Pair *p) {
    wlx_context_destroy(&p->fallback);
    wlx_context_destroy(&p->advances);
}

// Letter spacing for ap_frame's editor; 0 except in the negative-tracking
// test, which restores it.
static int ap_spacing;

// One editor frame on one context; mirrors the geom-cache fixture.
static void ap_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
    bool wrap, int mx, int my, bool clicked, float wheel, uint32_t mods,
    const bool *keys_pressed, const char *text)
{
    test_frame_begin_full(ctx, mx, my, clicked, clicked, wheel,
        NULL, keys_pressed, NULL, mods, text);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .wrap = wrap, .spacing = ap_spacing),
        "ap_editor", 1);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static WLX_Line_Index *ap_index(WLX_Context *ctx) {
    return ctx->editor_indices.count > 0 ? &ctx->editor_indices.items[0] : NULL;
}

static WLX_Editor_State *ap_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Editor_State))
            return (WLX_Editor_State *)slot->data;
    }
    return NULL;
}

// ============================================================================
// Whole-frame draw parity: every command of the frame identical per field
// ============================================================================

static void ap_assert_colors_equal(WLX_Color a, WLX_Color b) {
    ASSERT_EQ_INT(a.r, b.r);
    ASSERT_EQ_INT(a.g, b.g);
    ASSERT_EQ_INT(a.b, b.b);
    ASSERT_EQ_INT(a.a, b.a);
}

static void ap_assert_rects_equal(WLX_Rect a, WLX_Rect b) {
    ASSERT_EQ_F(a.x, b.x, 0.0f);
    ASSERT_EQ_F(a.y, b.y, 0.0f);
    ASSERT_EQ_F(a.w, b.w, 0.0f);
    ASSERT_EQ_F(a.h, b.h, 0.0f);
}

static void ap_assert_frames_equal(WLX_Context *ca, WLX_Context *cb) {
    size_t na = ca->arena.commands.count;
    size_t nb = cb->arena.commands.count;
    ASSERT_EQ_INT((long)na, (long)nb);
    WLX_Cmd *A = wlx_pool_commands(ca);
    WLX_Cmd *B = wlx_pool_commands(cb);
    for (size_t i = 0; i < na && i < nb; i++) {
        ASSERT_EQ_INT((long)A[i].type, (long)B[i].type);
        switch (A[i].type) {
        case WLX_CMD_RECT:
            ap_assert_rects_equal(A[i].data.rect.rect, B[i].data.rect.rect);
            ap_assert_colors_equal(A[i].data.rect.color, B[i].data.rect.color);
            break;
        case WLX_CMD_RECT_LINES:
            ap_assert_rects_equal(A[i].data.rect_lines.rect, B[i].data.rect_lines.rect);
            ASSERT_EQ_F(A[i].data.rect_lines.thick, B[i].data.rect_lines.thick, 0.0f);
            break;
        case WLX_CMD_RECT_ROUNDED:
            ap_assert_rects_equal(A[i].data.rect_rounded.rect, B[i].data.rect_rounded.rect);
            break;
        case WLX_CMD_RECT_ROUNDED_LINES:
            ap_assert_rects_equal(A[i].data.rect_rounded_lines.rect,
                B[i].data.rect_rounded_lines.rect);
            break;
        case WLX_CMD_LINE:
            ASSERT_EQ_F(A[i].data.line.x1, B[i].data.line.x1, 0.0f);
            ASSERT_EQ_F(A[i].data.line.y1, B[i].data.line.y1, 0.0f);
            ASSERT_EQ_F(A[i].data.line.x2, B[i].data.line.x2, 0.0f);
            ASSERT_EQ_F(A[i].data.line.y2, B[i].data.line.y2, 0.0f);
            break;
        case WLX_CMD_TEXT: {
            ASSERT_EQ_F(A[i].data.text.x, B[i].data.text.x, 0.0f);
            ASSERT_EQ_F(A[i].data.text.y, B[i].data.text.y, 0.0f);
            ASSERT_EQ_INT((long)A[i].data.text.text_len, (long)B[i].data.text.text_len);
            const char *ta = (const char *)&wlx_pool_scratch(ca)[A[i].data.text.text_off];
            const char *tb = (const char *)&wlx_pool_scratch(cb)[B[i].data.text.text_off];
            ASSERT_TRUE(memcmp(ta, tb, A[i].data.text.text_len) == 0);
            break;
        }
        case WLX_CMD_SCISSOR_BEGIN:
            ap_assert_rects_equal(A[i].data.scissor_begin.rect,
                B[i].data.scissor_begin.rect);
            break;
        default:
            break;
        }
    }
}

static void ap_assert_states_equal(WLX_Context *ca, WLX_Context *cb) {
    WLX_Editor_State *sa = ap_state(ca);
    WLX_Editor_State *sb = ap_state(cb);
    ASSERT_TRUE(sa != NULL && sb != NULL);
    ASSERT_EQ_INT((long)sa->caret.cursor_pos, (long)sb->caret.cursor_pos);
    ASSERT_EQ_INT((long)sa->caret.selection_anchor, (long)sb->caret.selection_anchor);
    ASSERT_EQ_INT((long)sa->first_line, (long)sb->first_line);
    ASSERT_EQ_INT((long)sa->first_row, (long)sb->first_row);
    ASSERT_EQ_F(sa->y_frac, sb->y_frac, 0.0f);
    ASSERT_EQ_F(sa->scroll_x, sb->scroll_x, 0.0f);
    ASSERT_EQ_F(sa->max_line_w, sb->max_line_w, 0.0f);
}

// Run one identical frame on both contexts and assert full parity.
static void ap_step(AP_Pair *p, char *buf_a, char *buf_b, size_t cap,
    size_t *len_a, size_t *len_b, bool wrap, int mx, int my, bool clicked,
    float wheel, uint32_t mods, const bool *keys_pressed, const char *text)
{
    ap_frame(&p->fallback, buf_a, cap, len_a, wrap, mx, my, clicked, wheel,
        mods, keys_pressed, text);
    ap_frame(&p->advances, buf_b, cap, len_b, wrap, mx, my, clicked, wheel,
        mods, keys_pressed, text);
    ASSERT_EQ_INT((long)*len_a, (long)*len_b);
    ASSERT_TRUE(memcmp(buf_a, buf_b, *len_a) == 0);
    ap_assert_frames_equal(&p->fallback, &p->advances);
    ap_assert_states_equal(&p->fallback, &p->advances);
}

static void ap_step_key(AP_Pair *p, char *buf_a, char *buf_b, size_t cap,
    size_t *len_a, size_t *len_b, bool wrap, WLX_Key_Code key, uint32_t mods)
{
    bool keys[WLX_KEY_COUNT] = {0};
    keys[key] = true;
    ap_step(p, buf_a, buf_b, cap, len_a, len_b, wrap, 0, 0, false, 0.0f,
        mods, keys, NULL);
}

// ============================================================================
// Pinned corpus
// ============================================================================

// Short mixed-content lines plus long lines that cross the advances chunk
// cap (a 1200-unit ASCII line, a tabbed line, a multibyte UTF-8 line), so
// chunk splices, tab-stop rounding, and the unit policy all engage.
static size_t ap_gen_corpus(char *buf, size_t cap) {
    static const char head[] =
        "plain ascii line\n"
        "\n"
        "tabs\tbetween\tsegments here\n"
        "\t\tleading and doubled\ttabs\n"
        "utf8 \xC3\xA9\xC3\xA9 mixed \xE4\xB8\xAD\xE6\x96\x87 tail\n"
        "bad \xFF\xFE bytes \x80 stray \xE2\x82 truncated\n"
        "crlf line\r\n"
        "prose  with  doubled  spaces  between  words  that  wrap  around  the  "
        "band  more  than  once  over  and  over  again  until  the  line  ends\n"
        "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk"
        " tail after a token that fills the band\n"
        "short zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz"
        "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz after an over-wide word\n"
        "            \n"
        "ends with a space \n"
        "clusters " GR_EACUTE " " GR_FLAG " " GR_FAMILY " " GR_HEART " tail\n";
    size_t off = sizeof(head) - 1;
    if (off >= cap) return 0;
    memcpy(buf, head, off);
    for (int i = 0; i < 1200 && off + 2 < cap; i++)
        buf[off++] = (char)('a' + i % 26);
    buf[off++] = '\n';
    for (int i = 0; i < 900 && off + 3 < cap; i++)
        buf[off++] = (i % 23 == 22) ? '\t' : (char)('A' + i % 26);
    buf[off++] = '\n';
    for (int i = 0; i < 400 && off + 4 < cap; i++) {
        buf[off++] = '\xC3';
        buf[off++] = (char)('\xA0' + i % 20);
    }
    buf[off++] = '\n';
    memcpy(buf + off, "ends without newline", 20);
    off += 20;
    buf[off] = '\0';
    return off;
}

// ============================================================================
// Record-stream parity (both geom paths and both measuring scans)
// ============================================================================

static void ap_assert_records_equal(const WLX_Text_Line_Record *a,
    const WLX_Text_Line_Record *b)
{
    ASSERT_EQ_INT((long)a->source_start, (long)b->source_start);
    ASSERT_EQ_INT((long)a->source_end, (long)b->source_end);
    ASSERT_EQ_INT((long)a->visible_start, (long)b->visible_start);
    ASSERT_EQ_INT((long)a->visible_end, (long)b->visible_end);
    ASSERT_EQ_INT((long)a->cursor_start, (long)b->cursor_start);
    ASSERT_EQ_INT((long)a->cursor_end, (long)b->cursor_end);
    ASSERT_EQ_INT((long)a->separator_start, (long)b->separator_start);
    ASSERT_EQ_INT((long)a->separator_end, (long)b->separator_end);
    ASSERT_EQ_F(a->measured_w, b->measured_w, 0.0f);
    ASSERT_EQ_F(a->measured_h, b->measured_h, 0.0f);
    ASSERT_EQ_F(a->advance_w, b->advance_w, 0.0f);
    ASSERT_EQ_F(a->line_h, b->line_h, 0.0f);
    ASSERT_TRUE(a->ended_by_newline == b->ended_by_newline);
    ASSERT_TRUE(a->empty_visual == b->empty_visual);
}

// Stream one hard line's records (one record unwrapped, all rows wrapped).
static size_t ap_stream_line(const WLX_Text_Build_Inputs *in_base,
    const WLX_Line_Index *idx, size_t line,
    WLX_Text_Line_Record *recs, size_t cap)
{
    WLX_Text_Build_Inputs in = *in_base;
    in.known_line_next = line + 1 < idx->count ? idx->offsets[line + 1] : in.length;
    WLX_Text_Build_Cursor cursor = { .text_unit_count = 0 };
    size_t off = idx->offsets[line];
    bool trailing = off == in.length && in.length > 0;
    size_t n = 0;
    for (;;) {
        WLX_Text_Build_Step step = wlx_text_build_step(&in, &cursor, off, trailing);
        if (!step.produced) break;
        if (n < cap) recs[n++] = step.line;
        else break;
        if (!wlx_text_mode_wraps(in.mode)) break;
        if (step.line.ended_by_newline || step.next_offset <= off
            || step.next_offset >= in.length) break;
        off = step.next_offset;
        trailing = false;
    }
    return n;
}

// Compare every line's record stream across all four scan paths: the
// fallback context's measuring base is the truth; its geom replay, the
// advances context's batched measuring scan, and the advances context's
// callback-filled geom replay must all reproduce it.
static void ap_assert_streams_equal(AP_Pair *p, const char *doc_a,
    const char *doc_b, size_t len, bool wrap, float w)
{
    WLX_Line_Index *ia = ap_index(&p->fallback);
    WLX_Line_Index *ib = ap_index(&p->advances);
    ASSERT_TRUE(ia != NULL && ib != NULL);
    ASSERT_EQ_INT((long)ia->count, (long)ib->count);
    WLX_Text_Style ts = { .font = 0, .font_size = 10,
        .color = {255, 255, 255, 255}, .spacing = 0 };
    WLX_Text_Build_Inputs base_a = {
        .ctx = &p->fallback, .text = doc_a, .length = len, .style = ts,
        .rect = { 0, 0, w, 1000 },
        .mode = wrap ? WLX_TEXT_BUILD_EDITOR_WRAP : WLX_TEXT_BUILD_EDITOR_LINE,
        .line_h = ia->geom.env.line_h,
        .text_unit_cap = WLX_TEXT_LINE_MAX_UNITS,
        .tab_advance = ia->geom.env.tab_advance,
    };
    WLX_Text_Build_Inputs base_b = base_a;
    base_b.ctx = &p->advances;
    base_b.text = doc_b;
    WLX_Text_Build_Inputs geom_a = base_a;
    geom_a.geom = &ia->geom;
    WLX_Text_Build_Inputs geom_b = base_b;
    geom_b.geom = &ib->geom;

    for (size_t line = 0; line < ia->count; line++) {
        WLX_Text_Line_Record ra[96], rb[96], ga[96], gb[96];
        size_t na = ap_stream_line(&base_a, ia, line, ra, 96);
        size_t nb = ap_stream_line(&base_b, ib, line, rb, 96);
        size_t nga = ap_stream_line(&geom_a, ia, line, ga, 96);
        size_t ngb = ap_stream_line(&geom_b, ib, line, gb, 96);
        ASSERT_EQ_INT((long)na, (long)nb);
        ASSERT_EQ_INT((long)na, (long)nga);
        ASSERT_EQ_INT((long)na, (long)ngb);
        for (size_t r = 0; r < na; r++) {
            ap_assert_records_equal(&ra[r], &rb[r]);
            ap_assert_records_equal(&ra[r], &ga[r]);
            ap_assert_records_equal(&ra[r], &gb[r]);
        }
    }
}

// ============================================================================
// Tests
// ============================================================================

TEST(advances_records_match_fallback_across_widths) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_corpus(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_corpus(buf_b, sizeof(buf_b));
    ASSERT_TRUE(len_a > 0 && len_a == len_b);

    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, false,
        0, 0, false, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, false,
        0, 0, false, 0.0f, 0, NULL, NULL);

    // Ascending reach extends entries in place (the advances side in
    // chunk-sized steps); the descending pass refits narrower widths from
    // the extended arrays. Every pass must reproduce the measuring build.
    float widths[] = { 12.0f, 60.0f, 200.0f, 900.0f, 8000.0f, 200.0f, 12.0f };
    for (size_t i = 0; i < sizeof(widths) / sizeof(widths[0]); i++) {
        ap_assert_streams_equal(&p, buf_a, buf_b, len_a, false, widths[i]);
    }
    ASSERT_TRUE(ap_adv_calls > 0);
    ap_pair_destroy(&p);
}

TEST(advances_wrap_rows_match_fallback) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_corpus(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_corpus(buf_b, sizeof(buf_b));

    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, true,
        0, 0, false, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, true,
        0, 0, false, 0.0f, 0, NULL, NULL);

    WLX_Line_Index *ia = ap_index(&p.fallback);
    ASSERT_TRUE(ia != NULL);
    ap_assert_streams_equal(&p, buf_a, buf_b, len_a, true, ia->geom.env.band_w);
    ASSERT_TRUE(ap_adv_calls > 0);
    ap_pair_destroy(&p);
}

TEST(advances_caret_x_and_hit_tests_match_fallback) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_corpus(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_corpus(buf_b, sizeof(buf_b));

    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, false,
        0, 0, false, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, false,
        0, 0, false, 0.0f, 0, NULL, NULL);

    WLX_Line_Index *ia = ap_index(&p.fallback);
    WLX_Line_Index *ib = ap_index(&p.advances);
    ASSERT_TRUE(ia != NULL && ib != NULL);
    WLX_Text_Style ts = { .font = 0, .font_size = 10,
        .color = {255, 255, 255, 255}, .spacing = 0 };
    float tab_advance = ia->geom.env.tab_advance;
    float line_h = ia->geom.env.line_h;

    for (size_t line = 0; line < ia->count; line++) {
        size_t start = ia->offsets[line];
        size_t next = line + 1 < ia->count ? ia->offsets[line + 1] : len_a;
        if (next <= start || next > len_a) continue;
        // Caret x at every byte offset of the line: retained-entry answers
        // (with the third form pinning the measured truth) must agree.
        // The store-less truth walk stays budget-capped from the line
        // start, while store-backed answers re-anchor past the budget and
        // keep resolving - the truth pin therefore applies within the
        // budget window; the two store paths must agree everywhere.
        for (size_t caret = start; caret <= next; caret++) {
            float xa = wlx_editor_caret_x(&(WLX_Text_Measure_Args){ &p.fallback, buf_a, len_a, ts, tab_advance, 0.0f }, &ia->geom, next, start, caret, WLX_TEXT_X_ANCHORED);
            float xb = wlx_editor_caret_x(&(WLX_Text_Measure_Args){ &p.advances, buf_b, len_b, ts, tab_advance, 0.0f }, &ib->geom, next, start, caret, WLX_TEXT_X_ANCHORED);
            ASSERT_EQ_F(xa, xb, 0.0f);
            if (caret - start <= (size_t)WLX_TEXT_LINE_MAX_UNITS) {
                float xt = wlx_editor_caret_x(&(WLX_Text_Measure_Args){ &p.fallback, buf_a, len_a, ts, tab_advance, 0.0f }, NULL, next, start, caret, WLX_TEXT_X_ANCHORED);
                ASSERT_EQ_F(xt, xb, 0.0f);
            }
        }
        // Hit tests across the line's width (plus slack on both sides).
        for (float x = -7.0f; x < 6200.0f; x += 37.0f) {
            size_t oa = wlx_editor_offset_at_x(&(WLX_Text_Measure_Args){ &p.fallback, buf_a, len_a, ts, tab_advance, 0.0f },
                line_h, ia, &ia->geom, line, 8000.0f, 0.0f, x);
            size_t ob = wlx_editor_offset_at_x(&(WLX_Text_Measure_Args){ &p.advances, buf_b, len_b, ts, tab_advance, 0.0f },
                line_h, ib, &ib->geom, line, 8000.0f, 0.0f, x);
            ASSERT_EQ_INT((long)oa, (long)ob);
        }
    }
    ap_pair_destroy(&p);
}

TEST(advances_scenario_no_wrap_draws_identically) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_corpus(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_corpus(buf_b, sizeof(buf_b));
    size_t cap = sizeof(buf_a);

    // Cold + idle.
    for (int i = 0; i < 3; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 0, 0, false, 0.0f, 0, NULL, NULL);
    // Vertical wheel.
    for (int i = 0; i < 4; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 30, 30, false, -1.0f, 0, NULL, NULL);
    // Horizontal sweep deep into the long lines (chunk splices engage).
    for (int i = 0; i < 12; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 30, 30, false, -3.0f, WLX_MOD_SHIFT, NULL, NULL);
    // Focus, type ASCII + multibyte + tab, then END and a shift selection.
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 60, 30, true, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 0, 0, false, 0.0f, 0, NULL, "x");
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 0, 0, false, 0.0f, 0, NULL, "\xC3\xA9");
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, false, WLX_KEY_TAB, 0);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, false, WLX_KEY_END, 0);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, false, WLX_KEY_LEFT, WLX_MOD_SHIFT);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, false, WLX_KEY_LEFT, WLX_MOD_SHIFT);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, false, WLX_KEY_HOME, WLX_MOD_SHIFT);
    // Selection span drawn from stored advances on both sides.
    for (int i = 0; i < 2; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, false, 0, 0, false, 0.0f, 0, NULL, NULL);
    ap_pair_destroy(&p);
}

TEST(advances_scenario_wrap_draws_identically) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_corpus(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_corpus(buf_b, sizeof(buf_b));
    size_t cap = sizeof(buf_a);

    for (int i = 0; i < 3; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 0, 0, false, 0.0f, 0, NULL, NULL);
    for (int i = 0; i < 6; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 30, 30, false, -1.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 60, 40, true, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 0, 0, false, 0.0f, 0, NULL, "yy");
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, true, WLX_KEY_ENTER, 0);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, true, WLX_KEY_BACKSPACE, 0);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, true, WLX_KEY_END, WLX_MOD_SHIFT);
    for (int i = 0; i < 2; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 0, 0, false, 0.0f, 0, NULL, NULL);
    ap_pair_destroy(&p);
}

TEST(advances_cold_build_batches_measure_traffic) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_corpus(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_corpus(buf_b, sizeof(buf_b));

    ap_slice_calls = 0;
    ap_frame(&p.fallback, buf_a, sizeof(buf_a), &len_a, false, 0, 0, false, 0.0f, 0, NULL, NULL);
    unsigned long long fallback_cold = ap_slice_calls;

    ap_slice_calls = 0;
    ap_adv_calls = 0;
    ap_frame(&p.advances, buf_b, sizeof(buf_b), &len_b, false, 0, 0, false, 0.0f, 0, NULL, NULL);
    unsigned long long advances_cold = ap_slice_calls + ap_adv_calls;

    // The batched cold build must collapse per-unit prefix traffic by an
    // order of magnitude, not merely dent it.
    ASSERT_TRUE(ap_adv_calls > 0);
    ASSERT_TRUE(advances_cold * 10 < fallback_cold);
    ap_pair_destroy(&p);
}

// A line of 300 ZWJ families (5400 bytes, 300 units; corpus macro from
// test_grapheme.c, same TU) crosses the advances chunk cap: every stored
// unit end on both paths is a family boundary, so no chunk splice falls
// inside a family, and the paths keep answering identical caret x and hit
// tests across it.
TEST(advances_cluster_units_never_split_at_chunk) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    static char buf_a[8192], buf_b[8192];
    size_t len = 0;
    memcpy(buf_a, "head\n", 5);
    len = 5;
    for (int i = 0; i < 300; i++) { memcpy(buf_a + len, GR_FAMILY, 18); len += 18; }
    memcpy(buf_a + len, "\ntail", 5);
    len += 5;
    memcpy(buf_b, buf_a, len);
    size_t len_a = len, len_b = len;

    // Wrapped: the line is two pieces, each with an entry of its own; their
    // units are the line's 300 families, and four of them (360 px) fit the
    // 383 px band per row.
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, true,
        0, 0, false, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, true,
        0, 0, false, 0.0f, 0, NULL, NULL);

    WLX_Line_Index *ia = ap_index(&p.fallback);
    WLX_Line_Index *ib = ap_index(&p.advances);
    ASSERT_TRUE(ia != NULL && ib != NULL);
    ASSERT_EQ_INT(3, (long)ib->count);
    size_t start = ib->offsets[1];
    size_t next = ib->offsets[2];
    ASSERT_EQ_INT(5, (long)start);
    ASSERT_EQ_INT(5 + 5400 + 1, (long)next);

    for (int which = 0; which < 2; which++) {
        WLX_Line_Index *idx = which == 0 ? ia : ib;
        size_t units = 0, entries = 0;
        for (size_t i = 0; i < idx->geom.count; i++) {
            const WLX_Text_Geom_Entry *e = &idx->geom.entries[i];
            if (!e->used || e->line_start < start || e->line_start >= next) continue;
            entries++;
            units += e->units;
            ASSERT_EQ_INT(0, (long)((e->line_start - start) % 18));
            for (size_t u = 0; u < e->units; u++)
                ASSERT_EQ_INT(0, (long)(e->unit_ends[u] % 18));
            for (size_t r = 0; r + 1 < e->rows; r++)
                ASSERT_EQ_INT(4, (long)(e->row_units[r + 1] - e->row_units[r]));
        }
        ASSERT_EQ_INT(2, (long)entries);
        ASSERT_EQ_INT(300, (long)units);
    }

    // Unwrapped: caret x and hit tests agree between the paths across the
    // line and answer boundaries only.
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, false,
        0, 0, false, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, sizeof(buf_a), &len_a, &len_b, false,
        0, 0, false, 0.0f, 0, NULL, NULL);
    ia = ap_index(&p.fallback);
    ib = ap_index(&p.advances);
    ASSERT_TRUE(ia != NULL && ib != NULL);
    WLX_Text_Style ts = { .font = 0, .font_size = 10,
        .color = {255, 255, 255, 255}, .spacing = 0 };
    float tab_advance = ia->geom.env.tab_advance;
    float line_h = ia->geom.env.line_h;
    for (size_t caret = start; caret <= next; caret += 6) {
        float xa = wlx_editor_caret_x(&(WLX_Text_Measure_Args){ &p.fallback, buf_a, len_a, ts, tab_advance, 0.0f }, &ia->geom, next, start, caret, WLX_TEXT_X_ANCHORED);
        float xb = wlx_editor_caret_x(&(WLX_Text_Measure_Args){ &p.advances, buf_b, len_b, ts, tab_advance, 0.0f }, &ib->geom, next, start, caret, WLX_TEXT_X_ANCHORED);
        ASSERT_EQ_F(xa, xb, 0.0f);
    }
    // The line's entry holds its units across two advances chunks.
    WLX_Text_Geom_Entry *whole = wlx_text_geom_find(&ib->geom, start, next);
    ASSERT_TRUE(whole != NULL && whole->units > (size_t)WLX_TEXT_ADVANCES_CHUNK);
    for (size_t u = 0; u < whole->units; u++)
        ASSERT_EQ_INT(0, (long)(whole->unit_ends[u] % 18));
    for (float x = -7.0f; x < 27500.0f; x += 97.0f) {
        size_t oa = wlx_editor_offset_at_x(&(WLX_Text_Measure_Args){ &p.fallback, buf_a, len_a, ts, tab_advance, 0.0f },
            line_h, ia, &ia->geom, 1, 30000.0f, 0.0f, x);
        size_t ob = wlx_editor_offset_at_x(&(WLX_Text_Measure_Args){ &p.advances, buf_b, len_b, ts, tab_advance, 0.0f },
            line_h, ib, &ib->geom, 1, 30000.0f, 0.0f, x);
        ASSERT_EQ_INT((long)oa, (long)ob);
        ASSERT_TRUE(wlx_text_unit_boundary(buf_a, len_a, oa));
    }
    ap_pair_destroy(&p);
}

// ============================================================================
// Contract: a backend answering in visual order is clamped and reported
// ============================================================================

static int ap_err_count;
static int ap_err_other_code;
static void ap_err_capture(const WLX_Error *e, void *user) {
    (void)user;
    ap_err_count++;
    if (e->code != WLX_ERR_BACKEND_ANSWER) ap_err_other_code++;
}

// The mock's advances reversed within the chunk: the shape a run shaped
// right to left reports (cluster x decreasing with the byte offset).
static size_t ap_measure_advances_decreasing(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user) {
    size_t n = mock_measure_text_advances(text, len, style, unit_ends, unit_count,
        out_advances, user);
    for (size_t i = 0; i < n / 2; i++) {
        float t = out_advances[i];
        out_advances[i] = out_advances[n - 1 - i];
        out_advances[n - 1 - i] = t;
    }
    return n;
}

TEST(advances_decreasing_backend_is_clamped_and_reported) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.measure_text = ap_measure_slice;
    ctx.backend.measure_text_advances = ap_measure_advances_decreasing;
    wlx_set_error_handler(&ctx, ap_err_capture, NULL);
    ap_err_count = 0;
    ap_err_other_code = 0;

    char buf[64];
    memcpy(buf, "abcdef", 7);
    size_t len = 6;
    ap_frame(&ctx, buf, sizeof(buf), &len, false, 0, 0, false, 0.0f, 0, NULL, NULL);

    // Reported as a backend answer outside its contract, and nothing else.
    ASSERT_TRUE(ap_err_count >= 1);
    ASSERT_EQ_INT(0, (long)ap_err_other_code);

    // Clamped: the retained entry holds a non-decreasing array. The mock's
    // 5px units reversed are 30,25,...,5, so the clamp flattens the run to
    // its first value at every unit.
    WLX_Line_Index *idx = ap_index(&ctx);
    ASSERT_TRUE(idx != NULL);
    WLX_Text_Geom_Entry *e = wlx_text_geom_find(&idx->geom, 0, len);
    ASSERT_TRUE(e != NULL);
    ASSERT_EQ_INT(6, (long)e->units);
    for (size_t u = 1; u < e->units; u++) ASSERT_TRUE(e->advances[u] >= e->advances[u - 1]);
    ASSERT_EQ_F(30.0f, e->advances[0], 0.0f);
    ASSERT_EQ_F(30.0f, e->advances[e->units - 1], 0.0f);

    // An idle frame replays the retained geometry: no fetch, no report.
    int reported = ap_err_count;
    ap_frame(&ctx, buf, sizeof(buf), &len, false, 0, 0, false, 0.0f, 0, NULL, NULL);
    ASSERT_EQ_INT((long)reported, (long)ap_err_count);

    wlx_set_error_handler(&ctx, NULL, NULL);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Negative tracking: an additive backend's prefix width dips on a glyph
// narrower than the spacing. Both measuring paths clamp the dip, so the
// per-unit fallback and the batched fill agree, and a wrapped row's ink
// extent never passes its measured extent.
// ============================================================================

#define AP_NEG_SPACING (-4)

// Additive per byte: 'i' and ' ' are 2 px, every other byte 6 px, plus
// the spacing between glyphs. At -4 a space or an 'i' shrinks the prefix.
static float ap_neg_prefix(const char *text, size_t len, int spacing) {
    if (len == 0) return 0.0f;
    float w = 0.0f;
    for (size_t i = 0; i < len; i++) w += (text[i] == 'i' || text[i] == ' ') ? 2.0f : 6.0f;
    return w + (float)spacing * (float)(len - 1);
}

static void ap_neg_measure_slice(const char *text, size_t len, WLX_Text_Style style,
                                 float *out_w, float *out_h, void *user) {
    (void)user;
    if (out_w) *out_w = ap_neg_prefix(text, len, style.spacing);
    if (out_h) *out_h = 10.0f;
}

static unsigned long long ap_neg_adv_calls;

static size_t ap_neg_advances(const char *text, size_t len, WLX_Text_Style style,
        const size_t *unit_ends, size_t unit_count, float *out_advances, void *user) {
    (void)user; (void)len;
    ap_neg_adv_calls++;
    for (size_t i = 0; i < unit_count; i++)
        out_advances[i] = ap_neg_prefix(text, unit_ends[i], style.spacing);
    return unit_count;
}

static size_t ap_neg_build(WLX_Context *ctx, const char *text, float w, WLX_Text_Build_Mode mode,
    WLX_Text_Line_Record *recs, size_t cap)
{
    WLX_Text_Style ts = { .font = 0, .font_size = 10,
        .color = {255, 255, 255, 255}, .spacing = AP_NEG_SPACING };
    test_frame_begin(ctx, 0, 0, false, false);
    WLX_Text_Build_Inputs in = {
        .ctx = ctx, .text = text, .length = strlen(text), .style = ts,
        .rect = { 0, 0, w, 1000 }, .mode = mode,
        .line_h = 10.0f, .text_unit_cap = (size_t)WLX_TEXT_RUN_MAX_UNITS,
    };
    WLX_Text_Build_Cursor cur = { .text_unit_count = 0 };
    size_t n = wlx_text_build_lines(&in, &cur, recs, cap);
    test_frame_end(ctx);
    return n;
}

TEST(advances_negative_tracking_arms_agree) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    p.fallback.backend.measure_text = ap_neg_measure_slice;
    p.advances.backend.measure_text = ap_neg_measure_slice;
    p.advances.backend.measure_text_advances = ap_neg_advances;
    ap_neg_adv_calls = 0;

    // Kernel records from both arms (rows stay inside one advances chunk
    // and tab-free), at every width, unwrapped and wrapped (the editor's
    // two modes, the ones that batch).
    static const char *texts[] = {
        "aaaa bbbb cccc dddd",
        "mi mi mimi i iii mmmm",
        "a i a i a i a i",
        "word  two   three",
    };
    WLX_Text_Line_Record ra[64], rb[64];
    for (size_t t = 0; t < sizeof texts / sizeof texts[0]; t++) {
        for (float w = 8.0f; w <= 60.0f; w += 2.0f) {
            for (int m = 0; m < 2; m++) {
                WLX_Text_Build_Mode mode = m ? WLX_TEXT_BUILD_EDITOR_WRAP : WLX_TEXT_BUILD_EDITOR_LINE;
                size_t na = ap_neg_build(&p.fallback, texts[t], w, mode, ra, 64);
                size_t nb = ap_neg_build(&p.advances, texts[t], w, mode, rb, 64);
                ASSERT_EQ_INT((long)na, (long)nb);
                for (size_t r = 0; r < na; r++) {
                    ap_assert_records_equal(&ra[r], &rb[r]);
                    ASSERT_TRUE(ra[r].advance_w <= ra[r].measured_w);
                }
            }
        }
    }
    ASSERT_TRUE(ap_neg_adv_calls > 0);   // the advances context batched

    // The editor in both modes: identical frames and states from both arms.
    ap_spacing = AP_NEG_SPACING;
    for (int wrap = 0; wrap < 2; wrap++) {
        char buf_a[128] = "aaaa bbbb cccc\nmi mi mimi i\nword two three";
        char buf_b[128] = "aaaa bbbb cccc\nmi mi mimi i\nword two three";
        size_t len_a = strlen(buf_a), len_b = strlen(buf_b);
        size_t cap = sizeof(buf_a);
        for (int i = 0; i < 2; i++)
            ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, wrap == 1, 0, 0, false, 0.0f, 0, NULL, NULL);
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, wrap == 1, 40, 9, true, 0.0f, 0, NULL, NULL);
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, wrap == 1, 0, 0, false, 0.0f, 0, NULL, " ii");
        ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, wrap == 1, WLX_KEY_END, WLX_MOD_SHIFT);
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, wrap == 1, 0, 0, false, 0.0f, 0, NULL, NULL);
    }
    ap_spacing = 0;

    // A wrapped label measures per unit: its cut rows end on a dipping space.
    test_frame_begin(&p.fallback, 0, 0, false, false);
    wlx_layout_begin(&p.fallback, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_label(&p.fallback, "aaaa bbbb cccc dddd", .font_size = 10,
            .spacing = AP_NEG_SPACING, .wrap = true, .width = 30);
    wlx_layout_end(&p.fallback);
    test_frame_end(&p.fallback);
    ap_pair_destroy(&p);
}

// ============================================================================
// A backend that refuses a cluster
// ============================================================================

// The SDL3 adapter ends an advances fill at a cluster it cannot place
// exactly (a ligature or contextual alternate: JetBrains Mono's "//" and
// "->"), and a run that starts at one returns 0. This callback refuses the
// same way at either pair, over the per-byte model.
static size_t ap_measure_advances_refusing(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user) {
    ap_adv_calls++;
    size_t filled = mock_measure_text_advances(text, len, style, unit_ends, unit_count,
        out_advances, user);
    size_t start = 0;
    for (size_t u = 0; u < filled; u++) {
        if (start + 1 < len && ((text[start] == '/' && text[start + 1] == '/')
                || (text[start] == '-' && text[start + 1] == '>'))) {
            return u;
        }
        start = unit_ends[u];
    }
    return filled;
}

// C-like lines with comments and arrows, two of them long enough to wrap
// at the fixture's 400 px; 36 hard lines, more than the band has rows, so
// the wrapped scrollbar probe stays out of the idle traffic.
static size_t ap_gen_code(char *buf, size_t cap) {
    static const char *lines[] = {
        "// A comment long enough to wrap: the retained rows must equal the scanned ones.",
        "int count = 0;   // a trailing comment after code",
        "node->next = head->next; head->next = node; // an arrow and a comment that wraps",
        "plain text without a refused pair",
        "\tif (p->len > cap) return false; // tab, arrow and comment",
        "",
    };
    size_t off = 0;
    for (int r = 0; r < 6; r++) {
        for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
            size_t n = strlen(lines[i]);
            if (off + n + 1 >= cap) break;
            memcpy(buf + off, lines[i], n);
            off += n;
            buf[off++] = '\n';
        }
    }
    buf[off] = '\0';
    return off;
}

// A wrapped editor over a backend that refuses "//" and "->": every row is
// retained, the refused rows measured per unit from the refusal on as the
// measuring scan does, so each frame draws exactly as the per-unit path
// does and an idle frame measures nothing more than the per-unit path's
// idle frame. (Dropped instead of retained, a refused line was re-measured
// per unit on every frame.)
TEST(advances_refused_cluster_wrap_rows_are_retained) {
    AP_Pair p;
    ap_pair_init(&p, 400, 120);
    p.advances.backend.measure_text_advances = ap_measure_advances_refusing;
    static char buf_a[8192], buf_b[8192];
    size_t len_a = ap_gen_code(buf_a, sizeof(buf_a));
    size_t len_b = ap_gen_code(buf_b, sizeof(buf_b));
    size_t cap = sizeof(buf_a);

    for (int i = 0; i < 3; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 0, 0, false, 0.0f, 0, NULL, NULL);
    ASSERT_TRUE(ap_adv_calls > 0);

    ap_slice_calls = 0;
    ap_frame(&p.fallback, buf_a, cap, &len_a, true, 0, 0, false, 0.0f, 0, NULL, NULL);
    unsigned long long fallback_idle = ap_slice_calls;
    ap_slice_calls = 0;
    ap_adv_calls = 0;
    ap_frame(&p.advances, buf_b, cap, &len_b, true, 0, 0, false, 0.0f, 0, NULL, NULL);
    ASSERT_EQ_INT(0, (long)ap_adv_calls);
    ASSERT_EQ_INT((long)fallback_idle, (long)ap_slice_calls);

    // Scroll, then edit a refused line: parity on every frame.
    for (int i = 0; i < 4; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 30, 30, false, -1.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 60, 15, true, 0.0f, 0, NULL, NULL);
    ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 0, 0, false, 0.0f, 0, NULL, "x");
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, true, WLX_KEY_ENTER, 0);
    ap_step_key(&p, buf_a, buf_b, cap, &len_a, &len_b, true, WLX_KEY_BACKSPACE, 0);
    for (int i = 0; i < 2; i++)
        ap_step(&p, buf_a, buf_b, cap, &len_a, &len_b, true, 0, 0, false, 0.0f, 0, NULL, NULL);
    ap_pair_destroy(&p);
}

// The unit fetch's per-unit arm never refuses: at every unit start before
// the text's end it yields exactly one unit, ending at the next unit
// boundary. The wrapped store relies on it - a refused batch falls to this
// arm and the row goes on - and asserts it rather than handle a refusal
// here.
TEST(advances_per_unit_fetch_always_yields_one_unit) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    static const char text[] = "ab\tc \xC3\xA9 \xE2\x82\xAC x\xFFy//z->w e\xCC\x81 end";
    size_t len = sizeof text - 1;
    for (int c = 0; c < 4; c++) {
        WLX_Text_Style st = { .font_size = c % 2 ? 16 : 10, .spacing = c / 2 };
        WLX_Text_Measure_Args m = { &ctx, text, len, st, c % 2 ? 32.0f : 0.0f, 10.0f };
        size_t ends[WLX_TEXT_ADVANCES_CHUNK];
        float advs[WLX_TEXT_ADVANCES_CHUNK], heights[WLX_TEXT_ADVANCES_CHUNK];
        size_t first_tab = SIZE_MAX;
        for (size_t pos = 0; pos < len; pos = wlx_text_unit_next(text, len, pos)) {
            size_t n = wlx_text_unit_fetch(&m, pos, 0, 0.0f, 64, false, ends, advs,
                heights, &first_tab);
            ASSERT_EQ_INT(1, (long)n);
            ASSERT_EQ_INT((long)wlx_text_unit_next(text, len, pos), (long)ends[0]);
        }
    }
    wlx_context_destroy(&ctx);
}

SUITE(advances_parity) {
    RUN_TEST(advances_cluster_units_never_split_at_chunk);
    RUN_TEST(advances_records_match_fallback_across_widths);
    RUN_TEST(advances_wrap_rows_match_fallback);
    RUN_TEST(advances_caret_x_and_hit_tests_match_fallback);
    RUN_TEST(advances_scenario_no_wrap_draws_identically);
    RUN_TEST(advances_scenario_wrap_draws_identically);
    RUN_TEST(advances_refused_cluster_wrap_rows_are_retained);
    RUN_TEST(advances_per_unit_fetch_always_yields_one_unit);
    RUN_TEST(advances_cold_build_batches_measure_traffic);
    RUN_TEST(advances_decreasing_backend_is_clamped_and_reported);
    RUN_TEST(advances_negative_tracking_arms_agree);
}
