// test_image.c - tests for wlx_image: scale modes, alignment anchors, src
// defaults, tint resolution, opacity-stack folding, and the flip (the label's
// and the button's image included).
// Included from test_main.c (single TU build).

// ============================================================================
// Test fixture
// ============================================================================

// Begin a frame on a square 200x200 root and open a single-slot vertical
// layout. The widget rect equals the root rect.
static void img_begin_square(WLX_Context *ctx) {
    rec_reset();
    memset(ctx, 0, sizeof(*ctx));
    ctx->backend = rec_backend();
    ctx->theme   = &wlx_theme_dark;
    ctx->rect    = wlx_rect(0, 0, 200, 200);
    test_frame_begin(ctx, 0, 0, false, false);
    wlx_layout_begin(ctx, 1, WLX_VERT);
}

static void img_end(WLX_Context *ctx) {
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    wlx_context_destroy(ctx);
}

// ============================================================================
// STRETCH + default src
// ============================================================================

TEST(image_stretch_dst_matches_widget_rect) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(64, 32));
    img_end(&ctx);

    ASSERT_EQ_INT(rec_count(WLX_CMD_TEXTURE), 1);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 200, 200}), 0.001f);
}

TEST(image_default_src_covers_full_texture) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(64, 32));
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 0, 64, 32}), 0.001f);
}

TEST(image_custom_src_subrect_passed_through) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(128, 128),
        .src = { 10, 20, 30, 40 });
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){10, 20, 30, 40}), 0.001f);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 200, 200}), 0.001f);
}

// ============================================================================
// NONE alignment
// ============================================================================

TEST(image_none_top_left) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 50),
        .scale = WLX_IMAGE_SCALE_NONE, .content_align = WLX_TOP_LEFT);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 50, 50}), 0.001f);
}

TEST(image_none_center) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 50),
        .scale = WLX_IMAGE_SCALE_NONE, .content_align = WLX_CENTER);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){75, 75, 50, 50}), 0.001f);
}

TEST(image_none_bottom_right) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 50),
        .scale = WLX_IMAGE_SCALE_NONE, .content_align = WLX_BOTTOM_RIGHT);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){150, 150, 50, 50}), 0.001f);
}

// ============================================================================
// FIT preserves aspect, letterboxes inside widget rect
// ============================================================================

TEST(image_fit_landscape_source_pillarboxes_vertically) {
    // 100x50 source, 200x200 widget: scale 2x to (200, 100), centered.
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(100, 50),
        .scale = WLX_IMAGE_SCALE_FIT, .content_align = WLX_CENTER);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 0, 100, 50}), 0.001f);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 50, 200, 100}), 0.001f);
}

TEST(image_fit_portrait_source_letterboxes_horizontally) {
    // 50x100 source, 200x200 widget: scale 2x to (100, 200), centered.
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 100),
        .scale = WLX_IMAGE_SCALE_FIT, .content_align = WLX_CENTER);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 0, 50, 100}), 0.001f);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){50, 0, 100, 200}), 0.001f);
}

TEST(image_fit_align_top_left_anchors_to_origin) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(100, 50),
        .scale = WLX_IMAGE_SCALE_FIT, .content_align = WLX_TOP_LEFT);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 200, 100}), 0.001f);
}

// ============================================================================
// FILL crops src rect to widget aspect; dst always equals widget rect
// ============================================================================

TEST(image_fill_landscape_source_horizontal_crop_center) {
    // 200x100 source (aspect 2:1), 200x200 widget (aspect 1:1).
    // Narrow s.w to 100, anchor center -> src.x = 50.
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(200, 100),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_CENTER);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){50, 0, 100, 100}), 0.001f);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 200, 200}), 0.001f);
}

TEST(image_fill_landscape_horizontal_crop_left_anchor) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(200, 100),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_LEFT);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 0, 100, 100}), 0.001f);
}

TEST(image_fill_landscape_horizontal_crop_right_anchor) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(200, 100),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_RIGHT);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){100, 0, 100, 100}), 0.001f);
}

TEST(image_fill_portrait_source_vertical_crop_center) {
    // 100x200 source (aspect 1:2), 200x200 widget (aspect 1:1).
    // Narrow s.h to 100, anchor center -> src.y = 50.
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(100, 200),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_CENTER);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 50, 100, 100}), 0.001f);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 200, 200}), 0.001f);
}

TEST(image_fill_portrait_vertical_crop_top_anchor) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(100, 200),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_TOP);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 0, 100, 100}), 0.001f);
}

TEST(image_fill_portrait_vertical_crop_bottom_anchor) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(100, 200),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_BOTTOM);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 100, 100, 100}), 0.001f);
}

TEST(image_fill_matching_aspect_no_crop) {
    // 100x100 source (aspect 1:1), 200x200 widget: src untouched.
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(100, 100),
        .scale = WLX_IMAGE_SCALE_FILL, .content_align = WLX_CENTER);
    img_end(&ctx);

    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){0, 0, 100, 100}), 0.001f);
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->rect, ((WLX_Rect){0, 0, 200, 200}), 0.001f);
}

// ============================================================================
// Tint + opacity resolution
// ============================================================================

TEST(image_default_tint_resolves_to_white) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 50));
    img_end(&ctx);

    // WLX_WHITE is (255, 255, 255, 255); default opacity 1.0 leaves it unchanged.
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.r, 255);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.g, 255);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.b, 255);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.a, 255);
}

TEST(image_explicit_tint_passes_through) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 50),
        .tint = WLX_RGBA(200, 100, 50, 255));
    img_end(&ctx);

    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.r, 200);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.g, 100);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.b, 50);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.a, 255);
}

TEST(image_opacity_stack_folds_into_tint_alpha) {
    rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = rec_backend();
    ctx.theme   = &wlx_theme_dark;
    ctx.rect    = wlx_rect(0, 0, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_push_opacity(&ctx, 0.5f);
    wlx_image(&ctx, rec_texture(50, 50));
    wlx_pop_opacity(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // 255 * 0.5 -> 128 (roundf in wlx_color_apply_opacity rounds half away from zero).
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.a, 128);
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.r, 255);
    wlx_context_destroy(&ctx);
}

TEST(image_explicit_opacity_overrides_default) {
    WLX_Context ctx;
    img_begin_square(&ctx);
    wlx_image(&ctx, rec_texture(50, 50),
        .tint = WLX_RGBA(255, 255, 255, 200), .opacity = 0.5f);
    img_end(&ctx);

    // Tint alpha 200 * opacity 0.5 -> 100.
    ASSERT_EQ_INT(rec_last(WLX_CMD_TEXTURE)->color.a, 100);
}
// ============================================================================
// .flip_y, and .texture_flip_y on a label and a button
// ============================================================================

typedef enum { FLIP_IMAGE, FLIP_LABEL, FLIP_BUTTON, FLIP_LABEL_TEXT, FLIP_BUTTON_TEXT, FLIP_KINDS } Flip_Kind;

// What the backend is handed for one picture, in a root of the given size.
static Rec_Call flip_draw(Flip_Kind kind, float w, float h, WLX_Texture texture, WLX_Rect src, bool flip,
                          WLX_Image_Scale scale, WLX_Align align) {
    WLX_Context ctx;
    rec_reset();
    memset(&ctx, 0, sizeof ctx);
    ctx.backend = rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, w, h);
    test_frame_begin(&ctx, -1, -1, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    // With a text beside it, the image is larger than its widget and cropped.
    const char *text = kind >= FLIP_LABEL_TEXT ? "ab" : "";
    float size = kind >= FLIP_LABEL_TEXT ? 90.0f : 0.0f;
    if (kind == FLIP_IMAGE) {
        wlx_image(&ctx, texture, .src = src, .flip_y = flip, .scale = scale, .content_align = align);
    } else if (kind == FLIP_LABEL || kind == FLIP_LABEL_TEXT) {
        wlx_label(&ctx, text, .texture = texture, .texture_src = src, .texture_flip_y = flip,
            .texture_scale = scale, .content_align = align, .image_size = size);
    } else {
        wlx_button(&ctx, text, .texture = texture, .texture_src = src, .texture_flip_y = flip,
            .texture_scale = scale, .content_align = align, .image_size = size);
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
    return *rec_last(WLX_CMD_TEXTURE);
}

// The rows of a picture seen the right way up. A 100x200 picture in a square
// shows half its rows: with the top kept, the upper half of what is seen is the
// lower half of what is stored.
TEST(image_flip_picks_the_rows_that_are_seen) {
    WLX_Texture tall = rec_texture(100, 200);
    WLX_Rect all = { 0 }, part = { 10, 20, 50, 60 };
    ASSERT_EQ_RECT(flip_draw(FLIP_IMAGE, 200, 200, tall, all, true, WLX_IMAGE_SCALE_STRETCH, WLX_CENTER).src,
                   ((WLX_Rect){ 0, 0, 100, -200 }), 0.001f);
    ASSERT_EQ_RECT(flip_draw(FLIP_IMAGE, 200, 200, tall, all, true, WLX_IMAGE_SCALE_FILL, WLX_TOP).src,
                   ((WLX_Rect){ 0, 100, 100, -100 }), 0.001f);
    ASSERT_EQ_RECT(flip_draw(FLIP_IMAGE, 200, 200, tall, all, true, WLX_IMAGE_SCALE_FILL, WLX_BOTTOM).src,
                   ((WLX_Rect){ 0, 0, 100, -100 }), 0.001f);
    // .src names the rows as they are stored: rows 20 to 80 of the texture.
    ASSERT_EQ_RECT(flip_draw(FLIP_IMAGE, 200, 200, tall, part, true, WLX_IMAGE_SCALE_STRETCH, WLX_CENTER).src,
                   ((WLX_Rect){ 10, 20, 50, -60 }), 0.001f);
}

// A flipped picture is the picture whose rows are stored the other way up: same
// place, same columns, and row for row the same, whatever fits or crops it.
TEST(image_flip_is_the_texture_stored_the_other_way_up) {
    static const int sizes[][2] = { { 100, 50 }, { 50, 100 }, { 90, 90 }, { 7, 300 } };
    static const float roots[][2] = { { 200, 200 }, { 60, 20 }, { 30, 150 } };
    int cropped = 0;
    for (Flip_Kind kind = 0; kind < FLIP_KINDS; kind++)
    for (int t = 0; t < 4; t++)
    for (int r = 0; r < 3; r++)
    for (int part = 0; part < 2; part++)
    for (WLX_Image_Scale scale = WLX_IMAGE_SCALE_STRETCH; scale <= WLX_IMAGE_SCALE_NONE; scale++)
    for (WLX_Align align = WLX_ALIGN_NONE; align <= WLX_BOTTOM_RIGHT; align++) {
        float w = (float)sizes[t][0], h = (float)sizes[t][1];
        WLX_Texture texture = rec_texture((int)w, (int)h);
        WLX_Rect src = part ? (WLX_Rect){ 1, 5, w - 3, h - 25 } : (WLX_Rect){ 0 };
        WLX_Rect mirrored = part ? (WLX_Rect){ 1, h - src.y - src.h, src.w, src.h } : (WLX_Rect){ 0 };
        Rec_Call got = flip_draw(kind, roots[r][0], roots[r][1], texture, src, true, scale, align);
        Rec_Call want = flip_draw(kind, roots[r][0], roots[r][1], texture, mirrored, false, scale, align);
        ASSERT_EQ_INT(want.type, got.type);
        if (want.type != WLX_CMD_TEXTURE) continue;   // cropped away, both of them
        ASSERT_EQ_RECT(got.rect, want.rect, 0.001f);
        ASSERT_EQ_F(want.src.x, got.src.x, 0.001f);
        ASSERT_EQ_F(want.src.w, got.src.w, 0.001f);
        ASSERT_EQ_F(-want.src.h, got.src.h, 0.001f);
        ASSERT_EQ_F(h - want.src.y - want.src.h, got.src.y, 0.001f);
        if (want.src.h < (part ? src.h : h) - 0.5f) cropped++;
    }
    ASSERT_TRUE(cropped > 100);
}

// ============================================================================
// Suite registration
// ============================================================================

SUITE(image) {
    RUN_TEST(image_stretch_dst_matches_widget_rect);
    RUN_TEST(image_default_src_covers_full_texture);
    RUN_TEST(image_custom_src_subrect_passed_through);

    RUN_TEST(image_none_top_left);
    RUN_TEST(image_none_center);
    RUN_TEST(image_none_bottom_right);

    RUN_TEST(image_fit_landscape_source_pillarboxes_vertically);
    RUN_TEST(image_fit_portrait_source_letterboxes_horizontally);
    RUN_TEST(image_fit_align_top_left_anchors_to_origin);

    RUN_TEST(image_fill_landscape_source_horizontal_crop_center);
    RUN_TEST(image_fill_landscape_horizontal_crop_left_anchor);
    RUN_TEST(image_fill_landscape_horizontal_crop_right_anchor);
    RUN_TEST(image_fill_portrait_source_vertical_crop_center);
    RUN_TEST(image_fill_portrait_vertical_crop_top_anchor);
    RUN_TEST(image_fill_portrait_vertical_crop_bottom_anchor);
    RUN_TEST(image_fill_matching_aspect_no_crop);


    RUN_TEST(image_default_tint_resolves_to_white);
    RUN_TEST(image_explicit_tint_passes_through);
    RUN_TEST(image_opacity_stack_folds_into_tint_alpha);
    RUN_TEST(image_explicit_opacity_overrides_default);

    RUN_TEST(image_flip_picks_the_rows_that_are_seen);
    RUN_TEST(image_flip_is_the_texture_stored_the_other_way_up);
}
