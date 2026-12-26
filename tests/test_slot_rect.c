// test_slot_rect.c - wlx_slot_rect, the next slot's rect for drawing an
// application does itself, and wlx_rect_divide, a rect divided as a layout
// of the same slots would divide it, without a context.
// Included from test_main.c (single TU build).

// ============================================================================
// wlx_slot_rect
// ============================================================================

// It takes the next slot, as a widget does: in order, at `.pos`, across
// `.span` slots (their gaps included), and inside the slot padding. A sized
// rect sits inside its slot as a widget's does.
TEST(slot_rect_takes_the_next_slot) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(40), WLX_SLOT_PX(50)), .padding = 0, .gap = 10);
    WLX_Rect a = wlx_slot_rect(&ctx);
    wlx_label(&ctx, "between");
    WLX_Rect c = wlx_slot_rect(&ctx, .padding = 5);
    wlx_layout_end(&ctx);
    wlx_layout_begin(&ctx, 3, WLX_HORZ, .padding = 0, .gap = 10);
    WLX_Rect s = wlx_slot_rect(&ctx, .span = 2);
    WLX_Rect p = wlx_slot_rect(&ctx, .pos = 2, .width = 20, .height = 10);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_F(0.0f, a.y, 0.0f);   ASSERT_EQ_F(30.0f, a.h, 0.0f);  ASSERT_EQ_F(400.0f, a.w, 0.0f);
    ASSERT_EQ_F(90.0f + 5.0f, c.y, 0.0f);                           // slot 2 at 30+10+40+10, padded
    ASSERT_EQ_F(50.0f - 10.0f, c.h, 0.0f);
    ASSERT_EQ_F(5.0f, c.x, 0.0f);
    // HORZ thirds of 400 with two 10 px gaps: 126.67 per slot.
    ASSERT_EQ_F(0.0f, s.x, 0.0f);
    ASSERT_EQ_F(263.0f, s.w, 1.0f);                                  // two slots and the gap between
    ASSERT_EQ_F(20.0f, p.w, 0.0f);
    ASSERT_EQ_F(10.0f, p.h, 0.0f);
    ASSERT_TRUE(p.x >= 273.0f);                                      // inside the third slot
    wlx_context_destroy(&ctx);
}

// In a CONTENT slot it reports only the size it is given. A given height
// sizes the slot. Once it stops giving one, it reports nothing, and the slot
// returns to the layout's floor for a CONTENT slot with nothing measured,
// 1 px. A widget without a height would offer last frame's cell instead, so
// the 40 px would hold for ever.
TEST(slot_rect_in_a_content_slot_reports_only_its_size) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    WLX_Rect content = {0}, next = {0};
    for (int frame = 0; frame < 8; frame++) {
        bool given = frame < 4;
        test_frame_begin(&ctx, -5, -5, false, false);
        wlx_layout_begin_s(&ctx, WLX_VERT,
            WLX_SIZES(WLX_SLOT_CONTENT, WLX_SLOT_PX(50)), .padding = 0, .gap = 0);
        content = given ? wlx_slot_rect(&ctx, .height = 40) : wlx_slot_rect(&ctx);
        next = wlx_slot_rect(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (frame == 3) {
            ASSERT_EQ_F(40.0f, content.h, 0.0f);
            ASSERT_EQ_F(40.0f, next.y, 0.0f);
        }
    }
    ASSERT_EQ_F(1.0f, content.h, 0.0f);
    ASSERT_EQ_F(1.0f, next.y, 0.0f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// wlx_rect_divide
// ============================================================================

// The rects a root layout of `count` slots gives over the 400 x 300 root,
// each taken by wlx_slot_rect.
#define SR_MAX 96
static void sr_layout_rects(WLX_Orient orient, size_t count, const WLX_Slot_Size *sizes,
                            float gap, WLX_Rect *out) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_layout_begin(&ctx, count, orient, .sizes = sizes, .padding = 0, .gap = gap);
    for (size_t i = 0; i < count; i++) {
        wlx_push_id(&ctx, (WLX_Id)i + 1);
        out[i] = wlx_slot_rect(&ctx);
        wlx_pop_id(&ctx);
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

static bool sr_rects_equal(const WLX_Rect *a, const WLX_Rect *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i].x != b[i].x || a[i].y != b[i].y || a[i].w != b[i].w || a[i].h != b[i].h) {
            printf("    rect %zu: divide {%g %g %g %g} layout {%g %g %g %g}\n", i,
                   (double)a[i].x, (double)a[i].y, (double)a[i].w, (double)a[i].h,
                   (double)b[i].x, (double)b[i].y, (double)b[i].w, (double)b[i].h);
            return false;
        }
    }
    return true;
}

// The same slots as a layout, rect for rect: PX, PERCENT, FLEX, min / max
// (the redistribution), a gap (a fractional one too), both orientations, equal division, and more
// slots than the stack holds (the heap path).
TEST(rect_divide_matches_a_layout) {
    static const WLX_Slot_Size px_pct[] = {
        { WLX_SIZE_PIXELS, 60, 0, 0 }, { WLX_SIZE_PERCENT, 25, 0, 0 },
        { WLX_SIZE_FLEX, 1, 0, 0 }, { WLX_SIZE_FLEX, 2, 0, 0 },
    };
    static const WLX_Slot_Size minmax[] = {
        { WLX_SIZE_FLEX, 1, 0, 40 }, { WLX_SIZE_FLEX, 1, 150, 0 }, { WLX_SIZE_FLEX, 3, 0, 0 },
    };
    static WLX_Slot_Size many[80];
    for (size_t i = 0; i < 80; i++)
        many[i] = (WLX_Slot_Size){ WLX_SIZE_FLEX, (float)(1 + i % 3), (i % 7 == 0) ? 3.0f : 0.0f, 0 };
    struct { WLX_Orient o; size_t n; const WLX_Slot_Size *s; float gap; } cases[] = {
        { WLX_HORZ, 4, px_pct, 7 }, { WLX_VERT, 4, px_pct, 0 },
        { WLX_HORZ, 3, minmax, 5 }, { WLX_VERT, 3, minmax, 3 },
        { WLX_HORZ, 7, NULL, 3 }, { WLX_VERT, 80, many, 1 },
        { WLX_HORZ, 4, px_pct, 2.4f }, { WLX_VERT, 7, NULL, 0.5f },
    };
    WLX_Rect r = wlx_rect(0, 0, 400, 300);
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
        WLX_Rect got[SR_MAX], want[SR_MAX];
        wlx_rect_divide(r, cases[c].o, cases[c].n, cases[c].s, cases[c].gap, got);
        sr_layout_rects(cases[c].o, cases[c].n, cases[c].s, cases[c].gap, want);
        ASSERT_TRUE(sr_rects_equal(got, want, cases[c].n));
    }
}

// CONTENT and FILL have nothing to resolve against: each takes a FLEX(1)
// share. A NULL size list divides equally, and a negative gap reads as 0.
TEST(rect_divide_content_and_fill_resolve_as_flex) {
    WLX_Slot_Size mixed[3] = { WLX_SLOT_CONTENT, WLX_SLOT_FILL, WLX_SLOT_FLEX(1) };
    WLX_Slot_Size flex[3]  = { WLX_SLOT_FLEX(1), WLX_SLOT_FLEX(1), WLX_SLOT_FLEX(1) };
    WLX_Rect r = wlx_rect(10, 20, 300, 90);
    WLX_Rect a[3], b[3], c[3], d[3];
    wlx_rect_divide(r, WLX_HORZ, 3, mixed, 6, a);
    wlx_rect_divide(r, WLX_HORZ, 3, flex, 6, b);
    ASSERT_TRUE(sr_rects_equal(a, b, 3));
    wlx_rect_divide(r, WLX_HORZ, 3, NULL, 6, c);
    ASSERT_TRUE(sr_rects_equal(c, b, 3));
    ASSERT_EQ_F(10.0f, c[0].x, 0.0f);
    ASSERT_EQ_F(20.0f, c[0].y, 0.0f);
    ASSERT_EQ_F(90.0f, c[0].h, 0.0f);
    wlx_rect_divide(r, WLX_HORZ, 3, NULL, -4, d);
    ASSERT_EQ_F(100.0f, d[0].w, 0.0f);
    ASSERT_EQ_F(110.0f, d[1].x, 0.0f);
}

SUITE(slot_rect) {
    RUN_TEST(slot_rect_takes_the_next_slot);
    RUN_TEST(slot_rect_in_a_content_slot_reports_only_its_size);
    RUN_TEST(rect_divide_matches_a_layout);
    RUN_TEST(rect_divide_content_and_fill_resolve_as_flex);
}
