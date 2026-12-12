// test_cache_index.c - the adapters' cache index (WLX_Cache_Index): the
// probe window, the eviction order counted by frame, the key, the clear and
// the drop, driven directly over a small table. The adapters' own suites keep
// one wiring test each (their frame hook and their table on this index).
// Included from test_main.c (single TU build).

#define CI_SLOTS 64
#define CI_LIMIT 8

static WLX_Cache_Slot ci_slots[CI_SLOTS];
static WLX_Cache_Index ci_index;

static void ci_reset(void) {
    memset(ci_slots, 0, sizeof ci_slots);
    WLX_Cache_Index init = WLX_CACHE_INDEX_INIT(ci_slots, CI_LIMIT);
    ci_index = init;
}

// A key of one style whose home is `home`, found by trying hashes; `id`
// starts the search apart, so keys of one home differ.
static WLX_Cache_Key ci_key(uint32_t home, uint32_t id) {
    for (uint64_t h = (uint64_t)id << 32; ; h++) {
        WLX_Cache_Key k = wlx_cache_key(1, 14, 0, 4, h);
        if (wlx_cache_home(&ci_index, &k) == home) return k;
    }
}

// Look the key up and, on a miss, fill the slot the lookup named. Returns
// whether it hit.
static bool ci_use(WLX_Cache_Key k) {
    WLX_Cache_Find f = wlx_cache_find(&ci_index, &k);
    if (!f.hit) wlx_cache_fill(&ci_index, f.slot, &k);
    return f.hit;
}

// A miss takes the first empty slot of its window; once the window is full,
// the slot used longest ago (counted in frames); with every slot used this
// frame, the window's first slot.
TEST(cache_index_miss_takes_an_empty_slot_then_the_oldest) {
    ci_reset();
    for (uint32_t i = 0; i < CI_LIMIT; i++) {
        wlx_cache_next_frame(&ci_index);
        WLX_Cache_Key k = ci_key(10, i);
        WLX_Cache_Find f = wlx_cache_find(&ci_index, &k);
        ASSERT_FALSE(f.hit);
        ASSERT_FALSE(f.evicts);
        ASSERT_EQ_INT(10 + (int)i, (int)f.slot);     // the first empty slot
        wlx_cache_fill(&ci_index, f.slot, &k);
    }
    // Use every entry but the one in slot 13 again, a frame later.
    wlx_cache_next_frame(&ci_index);
    for (uint32_t i = 0; i < CI_LIMIT; i++) {
        if (i != 3) ASSERT_TRUE(ci_use(ci_key(10, i)));
    }
    WLX_Cache_Key fresh = ci_key(10, 100);
    WLX_Cache_Find f = wlx_cache_find(&ci_index, &fresh);
    ASSERT_FALSE(f.hit);
    ASSERT_TRUE(f.evicts);
    ASSERT_EQ_INT(13, (int)f.slot);                   // used longest ago
    ASSERT_EQ_INT(CI_LIMIT, (int)f.steps);
    wlx_cache_fill(&ci_index, f.slot, &fresh);

    // Every slot used this frame: the window's first.
    WLX_Cache_Key other = ci_key(10, 101);
    f = wlx_cache_find(&ci_index, &other);
    ASSERT_TRUE(f.evicts);
    ASSERT_EQ_INT(10, (int)f.slot);
}

// A table filled well past its slots by earlier frames still keeps the
// entries the current frames repeat: a full window evicts the entry used
// longest ago, never one this frame used.
TEST(cache_index_keeps_a_frames_entries_in_a_full_table) {
    ci_reset();
    char buf[16];
    for (int i = 0; i < 3 * CI_SLOTS; i++) {
        if (i % 8 == 0) wlx_cache_next_frame(&ci_index);
        int n = snprintf(buf, sizeof buf, "x%d", i);
        (void)ci_use(wlx_cache_key(1, 14, 0, (size_t)n, wlx_hash_fnv1a64(buf, (size_t)n)));
    }
    for (int frame = 0; frame < 4; frame++) {
        wlx_cache_next_frame(&ci_index);
        int misses = 0;
        for (int i = 0; i < 10; i++) {
            int n = snprintf(buf, sizeof buf, "%d", 3150 + i);
            if (!ci_use(wlx_cache_key(1, 14, 0, (size_t)n, wlx_hash_fnv1a64(buf, (size_t)n)))) misses++;
        }
        if (frame == 0) ASSERT_EQ_INT(10, misses);    // all new
        else ASSERT_EQ_INT(0, misses);                // all kept
    }
}

// An entry used every frame stays however many new ones pass beside it:
// each hit stamps it with the current frame, so the evictions that make room
// take older entries. Ten entries a frame beside eight new ones, for six
// tables' worth of new ones. An eviction by age of storage alone would drop
// the ten once the new ones had filled the table.
TEST(cache_index_keeps_entries_used_every_frame_beside_new_ones) {
    ci_reset();
    char buf[16];
    int frames = 6 * CI_SLOTS / 8;
    int hot_misses = 0;
    for (int frame = 0; frame < frames; frame++) {
        wlx_cache_next_frame(&ci_index);
        for (int i = 0; i < 10; i++) {
            int n = snprintf(buf, sizeof buf, "hot%d", i);
            bool hit = ci_use(wlx_cache_key(1, 14, 0, (size_t)n, wlx_hash_fnv1a64(buf, (size_t)n)));
            if (frame > 0 && !hit) hot_misses++;
        }
        for (int i = 0; i < 8; i++) {
            int n = snprintf(buf, sizeof buf, "new%d", frame * 8 + i);
            (void)ci_use(wlx_cache_key(1, 14, 0, (size_t)n, wlx_hash_fnv1a64(buf, (size_t)n)));
        }
    }
    ASSERT_EQ_INT(0, hot_misses);
}

// Every part of the key tells entries apart: font, size, spacing, length and
// hash. A live entry of the same style and length but another hash, met in
// the window, counts as a collision.
TEST(cache_index_key_tells_every_part_apart) {
    ci_reset();
    WLX_Cache_Key base = ci_key(9, 0);
    uint64_t h = base.hash;
    WLX_Cache_Key keys[6] = {
        base,
        wlx_cache_key(2, 14, 0, 4, h),
        wlx_cache_key(1, 15, 0, 4, h),
        wlx_cache_key(1, 14, 1, 4, h),
        wlx_cache_key(1, 14, 0, 5, h),
        ci_key(9, 1),                    // the first's home and style, another hash
    };
    for (int i = 0; i < 6; i++) ASSERT_FALSE(ci_use(keys[i]));
    for (int i = 0; i < 6; i++) ASSERT_TRUE(ci_use(keys[i]));
    // The last key shares the first's home, style and length: looking it up
    // walks past the first, a collision.
    WLX_Cache_Find f = wlx_cache_find(&ci_index, &keys[5]);
    ASSERT_TRUE(f.hit);
    ASSERT_EQ_INT(1, (int)f.collisions);
}

// One string in many text styles keeps an entry in every style: the core
// measures a space in each style that asks for its line height, every frame.
// Equal hashes do not share a window, so twelve styles of one string (more
// than a window holds), one font at twelve sizes and twelve fonts at one
// size, all hit after the first frame. With the home taken from the hash
// alone they shared one window of eight and five missed every frame.
TEST(cache_index_keeps_one_string_in_many_styles) {
    uint64_t h = wlx_hash_fnv1a64(" ", 1);
    for (int shape = 0; shape < 2; shape++) {
        ci_reset();
        int steady_misses = 0;
        for (int frame = 0; frame < 6; frame++) {
            wlx_cache_next_frame(&ci_index);
            for (int s = 0; s < 12; s++) {
                WLX_Cache_Key k = shape == 0 ? wlx_cache_key(1, 10 + s, 0, 1, h)
                                             : wlx_cache_key((uintptr_t)(100 + s), 14, 0, 1, h);
                if (!ci_use(k) && frame > 0) steady_misses++;
            }
        }
        ASSERT_EQ_INT(0, steady_misses);
    }
}

// A clear empties every slot in one step; the generation's wrap resets every
// slot once and keeps the index usable.
TEST(cache_index_clear_empties_every_slot_and_survives_the_wrap) {
    ci_reset();
    WLX_Cache_Key k = ci_key(5, 1);
    ASSERT_FALSE(ci_use(k));
    ASSERT_TRUE(ci_use(k));
    wlx_cache_clear(&ci_index);
    ASSERT_FALSE(ci_use(k));
    ASSERT_TRUE(ci_use(k));

    ci_index.generation = UINT32_MAX;
    ci_slots[5].generation = UINT32_MAX;     // k, live at that generation
    ASSERT_TRUE(ci_use(k));
    wlx_cache_clear(&ci_index);
    ASSERT_EQ_INT(1, (int)ci_index.generation);
    for (int i = 0; i < CI_SLOTS; i++) ASSERT_EQ_INT(0, (int)ci_slots[i].generation);
    ASSERT_FALSE(ci_use(k));
}

// A drop empties one slot, which the next miss of its window takes first.
TEST(cache_index_drop_empties_one_slot) {
    ci_reset();
    ASSERT_FALSE(ci_use(ci_key(20, 1)));
    ASSERT_FALSE(ci_use(ci_key(20, 2)));
    wlx_cache_drop(&ci_index, 20);
    ASSERT_TRUE(ci_use(ci_key(20, 2)));
    WLX_Cache_Key k = ci_key(20, 3);
    WLX_Cache_Find f = wlx_cache_find(&ci_index, &k);
    ASSERT_FALSE(f.evicts);
    ASSERT_EQ_INT(20, (int)f.slot);
}

// The text environment the entries were measured under: a change is
// reported once, so the adapter clears once.
TEST(cache_index_reports_a_text_environment_change_once) {
    ci_reset();
    ASSERT_FALSE(wlx_cache_env_changed(&ci_index, 0));
    ASSERT_TRUE(wlx_cache_env_changed(&ci_index, 3));
    ASSERT_FALSE(wlx_cache_env_changed(&ci_index, 3));
}

// The slot count for a capacity: the smallest power of two above cap * 5/3.
TEST(cache_index_slot_count_for_a_capacity) {
    ASSERT_EQ_INT(4096, (int)WLX_CACHE_SLOTS_FOR(2048));
    ASSERT_EQ_INT(8192, (int)WLX_CACHE_SLOTS_FOR(4096));
    ASSERT_EQ_INT(2, (int)WLX_CACHE_SLOTS_FOR(1));
    ASSERT_EQ_INT(4096, (int)WLX_CACHE_POW2_GE(4096));
}

SUITE(cache_index) {
    RUN_TEST(cache_index_miss_takes_an_empty_slot_then_the_oldest);
    RUN_TEST(cache_index_keeps_a_frames_entries_in_a_full_table);
    RUN_TEST(cache_index_keeps_entries_used_every_frame_beside_new_ones);
    RUN_TEST(cache_index_key_tells_every_part_apart);
    RUN_TEST(cache_index_keeps_one_string_in_many_styles);
    RUN_TEST(cache_index_clear_empties_every_slot_and_survives_the_wrap);
    RUN_TEST(cache_index_drop_empties_one_slot);
    RUN_TEST(cache_index_reports_a_text_environment_change_once);
    RUN_TEST(cache_index_slot_count_for_a_capacity);
}
