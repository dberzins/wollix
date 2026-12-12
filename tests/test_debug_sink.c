// test_debug_sink.c - the WLX_DEBUG warning sink: the handler a caller
// installs (before the first frame included), the once-per-site table that
// goes quiet with one line when full, and the duplicate-id check that says
// when it stops. Included from test_main.c (single TU build, WLX_DEBUG).

typedef struct {
    int  calls;
    int  unsited;            // calls with no site (file NULL)
    char last[256];
    const char *last_file;
} DS_Log;

static void ds_capture(const char *file, int line, const char *msg, void *user) {
    (void)line;
    DS_Log *log = (DS_Log *)user;
    log->calls++;
    if (file == NULL) log->unsited++;
    log->last_file = file;
    snprintf(log->last, sizeof log->last, "%s", msg);
}

// A handler installed on a context that has not run a frame yet (its
// debug state does not exist until then) receives the first frame's
// warnings; clearing it restores the default sink.
TEST(debug_warn_handler_set_before_the_first_frame) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    DS_Log log = {0};
    wlx_set_debug_warn_handler(&ctx, ds_capture, &log);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 2, WLX_VERT);
    for (int i = 0; i < 2; i++) {
        wlx_label(&ctx, "same site");   // one line, no id push: a duplicate
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(1, log.calls);
    ASSERT_TRUE(strstr(log.last, "without wlx_push_id") != NULL);
    wlx_set_debug_warn_handler(&ctx, NULL, NULL);
    ASSERT_TRUE(ctx.dbg->warn_cb == NULL);
    ASSERT_TRUE(ctx.dbg->warn_user_data == NULL);
    wlx_context_destroy(&ctx);
}

// Once the once-per-site table is full, a new site cannot be kept to once:
// one suppression line goes out, and then every new site stays silent.
TEST(debug_warn_once_goes_quiet_when_full) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    DS_Log log = {0};
    wlx_set_debug_warn_handler(&ctx, ds_capture, &log);
    for (int i = 0; i < WLX_DBG_WARN_SITES_MAX; i++) {
        ASSERT_TRUE(wlx_dbg_warn_once(&ctx, "sink.c", 1000 + i, "site %d", i));
    }
    ASSERT_EQ_INT(WLX_DBG_WARN_SITES_MAX, log.calls);
    ASSERT_EQ_INT(0, log.unsited);
    // A site already remembered stays quiet.
    ASSERT_FALSE(wlx_dbg_warn_once(&ctx, "sink.c", 1000, "site again"));
    ASSERT_EQ_INT(WLX_DBG_WARN_SITES_MAX, log.calls);
    // The next new site, ten times: one line, the suppression notice.
    for (int k = 0; k < 10; k++) {
        ASSERT_FALSE(wlx_dbg_warn_once(&ctx, "sink.c", 5000, "one site too many"));
    }
    ASSERT_EQ_INT(WLX_DBG_WARN_SITES_MAX + 1, log.calls);
    ASSERT_EQ_INT(1, log.unsited);
    ASSERT_TRUE(strstr(log.last, "suppressed") != NULL);
    // Further new sites: silent.
    ASSERT_FALSE(wlx_dbg_warn_once(&ctx, "sink.c", 6000, "and another"));
    ASSERT_EQ_INT(WLX_DBG_WARN_SITES_MAX + 1, log.calls);
    wlx_context_destroy(&ctx);
}

// The duplicate-id check tracks a bounded number of widget sites per
// frame; when it stops, it says so, once per context.
TEST(duplicate_id_check_reports_its_stop_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    DS_Log log = {0};
    wlx_set_debug_warn_handler(&ctx, ds_capture, &log);
    int sites = WLX_DBG_SITE_HITS_MAX;   // past the three-quarter stop
    for (int frame = 0; frame < 2; frame++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        for (int i = 0; i < sites; i++) {
            wlx_dbg_interaction_id(&ctx, (WLX_Id)(i + 1) * 0x9E3779B97F4A7C15ull, "sites.c", i);
        }
        test_frame_end(&ctx);
    }
    ASSERT_EQ_INT(1, log.calls);
    ASSERT_TRUE(strstr(log.last, "duplicate-id check stopped") != NULL);
    ASSERT_TRUE(log.last_file != NULL && strcmp(log.last_file, "sites.c") == 0);
    wlx_context_destroy(&ctx);
}

SUITE(debug_sink) {
    RUN_TEST(debug_warn_handler_set_before_the_first_frame);
    RUN_TEST(debug_warn_once_goes_quiet_when_full);
    RUN_TEST(duplicate_id_check_reports_its_stop_once);
}
