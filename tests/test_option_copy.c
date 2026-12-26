// test_option_copy.c - every WLX_*_COPY(src) group copies every field its
// WLX_*_FIELDS group declares. A field added to a group but not to its
// COPY would be silently zeroed where a compound widget hands options on
// (the dropdown and menu-button faces). The check reads the two macros'
// expansions as text: the field names declared, against the
// `.name = (src).name` pairs copied.
// Included from test_main.c (single TU build).

// Variadic: a COPY expansion is a comma-separated initializer list.
#define OC_STR_(...) #__VA_ARGS__
#define OC_STR(...) OC_STR_(__VA_ARGS__)

#define OC_NAMES_MAX 96
#define OC_NAME_LEN  48

typedef struct {
    char name[OC_NAMES_MAX][OC_NAME_LEN];
    size_t count;
    bool overflow;   // a name did not fit: the lists are incomplete
} OC_Names;

static bool oc_ident_char(char c, bool first) {
    return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (!first && c >= '0' && c <= '9');
}

static void oc_add(OC_Names *n, const char *s, size_t len) {
    if (n->count >= OC_NAMES_MAX || len >= OC_NAME_LEN) {
        n->overflow = true;
        return;
    }
    memcpy(n->name[n->count], s, len);
    n->name[n->count][len] = '\0';
    n->count++;
}

static bool oc_has(const OC_Names *n, const char *name) {
    for (size_t i = 0; i < n->count; i++) {
        if (strcmp(n->name[i], name) == 0) return true;
    }
    return false;
}

// The declared names: the last identifier of each `;`-separated
// declaration.
static void oc_fields(const char *text, OC_Names *out) {
    out->count = 0;
    out->overflow = false;
    const char *last = NULL;
    size_t last_len = 0;
    for (const char *p = text; ; ) {
        if (*p == ';' || *p == '\0') {
            if (last != NULL) oc_add(out, last, last_len);
            last = NULL;
            if (*p == '\0') break;
            p++;
        } else if (oc_ident_char(*p, true)) {
            const char *s = p;
            while (oc_ident_char(*p, false)) p++;
            last = s;
            last_len = (size_t)(p - s);
        } else {
            p++;
        }
    }
}

// The copied names: each `.name = (src).name`, with the same name on both
// sides. A pair whose sides differ counts as copying nothing.
static void oc_copies(const char *text, OC_Names *out) {
    out->count = 0;
    out->overflow = false;
    char tok[16][OC_NAME_LEN];
    size_t nt = 0;
    for (const char *p = text; *p != '\0'; ) {
        if (*p == ' ' || *p == '\t' || *p == '\n') { p++; continue; }
        char cur[OC_NAME_LEN];
        if (oc_ident_char(*p, true)) {
            const char *s = p;
            while (oc_ident_char(*p, false)) p++;
            size_t len = (size_t)(p - s);
            if (len >= OC_NAME_LEN) len = OC_NAME_LEN - 1;
            memcpy(cur, s, len);
            cur[len] = '\0';
        } else {
            cur[0] = *p++;
            cur[1] = '\0';
        }
        if (nt == 16) {
            memmove(tok[0], tok[1], sizeof tok[0] * 15);
            nt = 15;
        }
        memcpy(tok[nt++], cur, strlen(cur) + 1);
        // . name = ( src ) . name
        if (nt >= 8) {
            size_t b = (size_t)nt - 8;
            if (strcmp(tok[b], ".") == 0 && strcmp(tok[b + 2], "=") == 0
                && strcmp(tok[b + 3], "(") == 0 && strcmp(tok[b + 4], "src") == 0
                && strcmp(tok[b + 5], ")") == 0 && strcmp(tok[b + 6], ".") == 0
                && strcmp(tok[b + 1], tok[b + 7]) == 0) {
                oc_add(out, tok[b + 1], strlen(tok[b + 1]));
            }
        }
    }
}

// Every declared field is copied, and the COPY names nothing else. Returns
// the problems found; `report` prints each.
static int oc_check(const char *group, const char *fields_text, const char *copy_text,
    bool report) {
    static OC_Names fields, copies;   // a few KB each: kept off the stack
    oc_fields(fields_text, &fields);
    oc_copies(copy_text, &copies);
    int bad = 0;
    for (size_t i = 0; i < fields.count; i++) {
        if (!oc_has(&copies, fields.name[i])) {
            if (report) printf("    %s_COPY does not copy .%s\n", group, fields.name[i]);
            bad++;
        }
    }
    for (size_t i = 0; i < copies.count; i++) {
        if (!oc_has(&fields, copies.name[i])) {
            if (report) printf("    %s_COPY copies .%s, which %s_FIELDS does not declare\n",
                group, copies.name[i], group);
            bad++;
        }
    }
    if (fields.count == 0 || fields.overflow || copies.overflow) {
        if (report) printf("    %s: the field lists could not be read whole\n", group);
        bad++;
    }
    return bad;
}

#define OC_GROUP(g) \
    bad += oc_check("WLX_" #g, OC_STR(WLX_##g##_FIELDS), OC_STR(WLX_##g##_COPY(src)), true)

TEST(option_copy_groups_copy_every_field) {
    int bad = 0;
    OC_GROUP(LAYOUT_SLOT);
    OC_GROUP(SHADOW);
    OC_GROUP(GLOW);
    OC_GROUP(GRADIENT);
    OC_GROUP(CONTAINER_DECOR);
    OC_GROUP(SLOT_DECOR);
    OC_GROUP(ARROW_NAV);
    OC_GROUP(CONTENT_PADDING);
    OC_GROUP(WIDGET_SIZING);
    OC_GROUP(WIDGET_STATE);
    OC_GROUP(TEXT_TYPOGRAPHY);
    OC_GROUP(TEXT_COLOR);
    OC_GROUP(TEXT_OVERFLOW);
    OC_GROUP(BORDER);
    OC_GROUP(STROKE);
    ASSERT_EQ_INT(0, bad);
}

// The reader itself: a declared field missing from a copy is found.
TEST(option_copy_reader_finds_a_missing_field) {
    ASSERT_EQ_INT(1, oc_check("TEST", "int a; float b", ".a = (src).a", false));
    ASSERT_EQ_INT(0, oc_check("TEST", "int a; float b", ".a = (src).a, .b = (src).b", false));
    ASSERT_EQ_INT(1, oc_check("TEST", "int a", ".a = (src).b", false));
    ASSERT_EQ_INT(1, oc_check("TEST", "int a", ".a = (src).a, .c = (src).c", false));
}

SUITE(option_copy) {
    RUN_TEST(option_copy_groups_copy_every_field);
    RUN_TEST(option_copy_reader_finds_a_missing_field);
}
