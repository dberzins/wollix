// text_check.c - the web host's text measuring, checked through the real
// bridge. `make web-check` builds it with the published modules' flags and
// runs tools/web_check.py, which loads it in a headless browser, picks a
// scenario through check_configure (called before the host's init call)
// and reads the results through the exports below. Not a demo: nothing
// here is published.
//
// Scenarios:
//   CHECK_ACCURACY  A blank frame; the driver then calls check_accuracy,
//                   which compares the backend's measure_text_advances
//                   with a whole-prefix measure_text at every unit
//                   end of three text sets: 400 generated log lines, short
//                   UI strings, and a mixed set (accents, combining marks,
//                   CJK, emoji sequences, Greek, Cyrillic, programming
//                   ligature sequences, tabs, CJK punctuation, Hindi,
//                   Arabic, Hangul jamo, a long unspaced CJK line).
//   CHECK_EDITOR    A 28 px status line over a read-only wlx_editor showing
//                   a generated 10 MiB log, coloured by level, with line
//                   numbers and no wrap: the page-sized moves and resting
//                   frames the driver measures.
//   CHECK_FONTS     Font loading: a face loaded in init and one whose file is
//                   missing, both measured in the first frame; a third face
//                   loaded on frame 10, whose file the driver's server
//                   delays, so it arrives while the loop rests.
//   CHECK_FONTS_SCHEDULE, CHECK_FONTS_COPY
//                   CHECK_FONTS with the init face held longer, for two
//                   ways a frame could run before the start-up hold ends:
//                   init asks for a frame (wlx_wasm_schedule_frame), or the
//                   driver presses Ctrl+C while the face is held. The first
//                   frame must still measure in the init face.
//   CHECK_SHORTCUTS A find field that Ctrl+F focuses. init keeps the shortcuts
//                   of F, F3 and A from the browser and tries four keys that
//                   cannot be kept; the driver presses keys and asks what the
//                   application read.
//   CHECK_CLIPBOARD A field, a password field and a button that copies a text of
//                   its own, in rows of 40 px. The driver presses Ctrl+C and
//                   its relatives and asks what the browser's copy event gets.
//   CHECK_SHARED    A page Wollix shares with other HTML (an iframe, or a canvas
//                   beside it): four rows of 36 px with a 6 px gap under 8 px of
//                   padding, a field, two buttons and a field (face 1: three
//                   buttons and a label), over a scroll panel of 40 rows of
//                   24 px. The driver moves the browser's focus in and out with
//                   Tab and asks which row holds the focus; it turns the wheel
//                   over the panel and asks for the panel's offset, and it
//                   binds the context again to see the host's claims reset.
//   CHECK_SHAPES    Outlines and lines of every thickness, white on black, one in
//                   each cell of a grid, and a row of flipped and tinted textures;
//                   the driver reads the canvas back.
//
// Faces: 0 is the default face; 1 is JetBrains Mono, loaded in init in
// every scenario; 2 is JetBrains Mono Bold and 3 a missing file, both only
// in CHECK_FONTS. The font files are served beside the page; a "delay"
// query asks the driver's server to hold the response that many seconds,
// so CHECK_FONTS can tell a first frame that waited for its face from one
// that did not, and have its late face arrive while the loop rests.
//
// Source text is ASCII; the mixed set spells its bytes as hex escapes.

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_editor.h"
#include "wollix_wasm.h"

#define CHECK_ACCURACY 1u
#define CHECK_EDITOR   2u
#define CHECK_FONTS    3u
#define CHECK_FONTS_SCHEDULE 4u
#define CHECK_FONTS_COPY     5u
#define CHECK_SHORTCUTS      6u
#define CHECK_CLIPBOARD      7u
#define CHECK_SHARED         8u
#define CHECK_SHAPES         9u
#define CHECK_IS_FONTS(s) ((s) >= CHECK_FONTS && (s) <= CHECK_FONTS_COPY)

#define CHECK_LATE_FRAME 10u     // CHECK_FONTS loads face 2 on this frame

#define CHECK_DOC_BYTES  ((size_t)10 * 1024u * 1024u)
#define CHECK_LOG_LINES  400u
#define CHECK_FACES      4u
#define CHECK_COUNT(a)   ((uint32_t)(sizeof(a) / sizeof((a)[0])))

WLX_Input_State wlx_wasm_input_state = {0};

static WLX_Context   g_ctx;
static WLX_Wasm_Pool g_pool;
static WLX_Allocator g_alloc;

static uint32_t g_scenario = CHECK_EDITOR;
static uint32_t g_face = 0;            // the editor scenario's face
static WLX_Font g_faces[CHECK_FACES];  // index 0 is the backend default

static char  *g_doc;
static size_t g_len, g_cap, g_lines;
static uint32_t g_frames;

// ---- The generated log --------------------------------------------------
// "2026-11-18 09:54:15.123 LEVEL [module] word word ... id=NNNNNN\n", 60 to
// about 170 bytes a line, from a fixed xorshift seed: the same document on
// every run and in every browser.

static uint32_t g_rng = 2463534242u;

static uint32_t rng(void) {
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
    return g_rng;
}

static size_t put(char *dst, const char *s) {
    size_t n = strlen(s);
    memcpy(dst, s, n);
    return n;
}

static size_t put_num(char *dst, uint32_t v, int width) {
    for (int i = width - 1; i >= 0; i--) { dst[i] = (char)('0' + v % 10); v /= 10; }
    return (size_t)width;
}

static const char *const LEVELS[4]  = { "INFO ", "DEBUG", "WARN ", "ERROR" };
static const char *const MODULES[8] = { "net", "cache", "auth", "db", "render", "sched", "io", "api" };
static const char *const WORDS[16]  = {
    "request", "completed", "connection", "timeout", "retrying", "payload", "accepted",
    "session", "expired", "flushed", "queue", "worker", "started", "checksum", "mismatch", "ok",
};

static size_t gen_line(char *dst, uint32_t n) {
    size_t k = 0;
    uint32_t ms = n * 37u;
    k += put(dst + k, "2026-11-18 ");
    k += put_num(dst + k, 9 + (ms / 3600000u) % 14, 2); dst[k++] = ':';
    k += put_num(dst + k, (ms / 60000u) % 60, 2);       dst[k++] = ':';
    k += put_num(dst + k, (ms / 1000u) % 60, 2);        dst[k++] = '.';
    k += put_num(dst + k, ms % 1000u, 3);               dst[k++] = ' ';
    uint32_t r = rng();
    uint32_t lv = r % 100;
    k += put(dst + k, LEVELS[lv < 70 ? 0 : lv < 90 ? 1 : lv < 97 ? 2 : 3]);
    dst[k++] = ' '; dst[k++] = '[';
    k += put(dst + k, MODULES[(r >> 8) & 7]);
    dst[k++] = ']';
    uint32_t words = 3 + ((r >> 12) % 14);
    for (uint32_t w = 0; w < words; w++) {
        dst[k++] = ' ';
        k += put(dst + k, WORDS[rng() & 15]);
    }
    k += put(dst + k, " id=");
    k += put_num(dst + k, rng() % 1000000u, 6);
    dst[k++] = '\n';
    return k;
}

// Lines up to max_lines, or up to max_bytes of text: the accuracy set needs
// the first 400 lines, the editor the whole 10 MiB.
static void gen_doc(size_t max_bytes, size_t max_lines) {
    g_cap = max_bytes + 256;
    g_doc = (char *)malloc(g_cap);
    g_len = 0; g_lines = 0;
    while (g_len + 256 < max_bytes && g_lines < max_lines) {
        g_len += gen_line(g_doc + g_len, (uint32_t)g_lines);
        g_lines++;
    }
    g_doc[g_len] = '\0';
}

// ---- The other two sets -------------------------------------------------

static const char *const UI_SET[] = {
    "Total revenue: 11,111 USD", "AVATAR Tower Wave", "Yearly Overview", "Today: 7 tasks, 11 done",
    "Type your notes here...", "WARNING: low disk space on /var", "Frame 4.77 ms", "Settings / Theme Lab",
    "The quick brown fox jumps over the lazy dog", "LTA VAT To Wa Yo Te Pa", "Accept and continue",
    "File  Edit  View  Help", "Fly away, Ty! Valley of Tears.", "r/C_Programming", "\"quoted\" 'text'",
    "1111111111 7777 4444", "WAVE AWAY LYNX", "Kerning: AV To Ty Yo We", "Search results (37)",
    "Last updated 2026-11-19 19:20", "Woven UI for C.", "Notes - incident 4521", "Office efficient affix",
};

// A hex escape takes every hex digit after it, so a literal breaks after an
// escape whose next character is one.
static const char *const MIXED_SET[] = {
    // naive cafe -- resume 1/2 EUR +-, with their accents and signs
    "na\xC3\xAFve caf\xC3\xA9 \xE2\x80\x94 r\xC3\xA9sum\xC3\xA9 \xC2\xBD \xE2\x82\xAC \xC2\xB1",
    // e, a and o with combining acute, grave and circumflex marks
    "e\xCC\x81 a\xCC\x80 o\xCC\x82 combining marks e\xCC\x81" "e\xCC\x81" "e\xCC\x81",
    // eight CJK characters (Japanese "the text of Japanese")
    "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE3\x83\x86\xE3\x82\xAD\xE3\x82\xB9\xE3\x83\x88"
        " mixed with ASCII 123",
    // a face, a thumb with a skin tone, a ZWJ family, the Latvian flag
    "emoji \xF0\x9F\x98\x80 \xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD "
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7 "
        "\xF0\x9F\x87\xB1\xF0\x9F\x87\xBB flags and ZWJ",
    "code: a -> b => c != d === e <= f >= g // h :: i",
    // "Ellenika" in Greek, "and Cyrillic" in Russian
    "\xCE\x95\xCE\xBB\xCE\xBB\xCE\xB7\xCE\xBD\xCE\xB9\xCE\xBA\xCE\xAC \xD0\xB8 "
        "\xD0\xBA\xD0\xB8\xD1\x80\xD0\xB8\xD0\xBB\xD0\xBB\xD0\xB8\xD1\x86\xD0\xB0 together",
    "tabs\tare\tsplit\tby\tthe\tcore",
    // Japanese "hello, world." with an ideographic comma and full stop, the
    // punctuation a Latin face's fallback widens beside CJK
    "\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF\xE3\x80"
        "\x81\xE4\xB8\x96\xE7\x95\x8C\xE3\x80\x82",
    // Japanese corner brackets, commas, full stops and full-width parentheses
    "\xE3\x80\x8C\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81"
        "\xAF\xE3\x80\x8D\xE3\x80\x81\xE3\x80\x8C\xE4\xB8\x96\xE7\x95\x8C\xE3"
        "\x80\x8D\xE3\x80\x82\xEF\xBC\x88\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88"
        "\xEF\xBC\x89",
    // Hindi "hello world, Hindi, kshatriya": conjuncts and vowel signs
    "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5"
        "\x87 \xE0\xA4\xA6\xE0\xA5\x81\xE0\xA4\xA8\xE0\xA4\xBF\xE0\xA4\xAF"
        "\xE0\xA4\xBE \xE0\xA4\xB9\xE0\xA4\xBF\xE0\xA4\xA8\xE0\xA5\x8D\xE0"
        "\xA4\xA6\xE0\xA5\x80 \xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7\xE0\xA4"
        "\xA4\xE0\xA5\x8D\xE0\xA4\xB0\xE0\xA4\xBF\xE0\xA4\xAF",
    // Arabic "hello world": joining forms
    "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 \xD8\xA8\xD8\xA7\xD9\x84"
        "\xD8\xB9\xD8\xA7\xD9\x84\xD9\x85",
    // Korean "Hangul" spelled in six conjoining jamo
    "\xE1\x84\x92\xE1\x85\xA1\xE1\x86\xAB\xE1\x84\x80\xE1\x85\xB3\xE1\x86"
        "\xAF",
    // 64 unspaced Japanese characters with punctuation, past the word-split
    // restart at 32 units
    "\xE5\x90\xBE\xE8\xBC\xA9\xE3\x81\xAF\xE7\x8C\xAB\xE3\x81\xA7\xE3\x81"
        "\x82\xE3\x82\x8B\xE3\x80\x82\xE5\x90\x8D\xE5\x89\x8D\xE3\x81\xAF\xE3"
        "\x81\xBE\xE3\x81\xA0\xE7\x84\xA1\xE3\x81\x84\xE3\x80\x82\xE3\x81\xA9"
        "\xE3\x81\x93\xE3\x81\xA7\xE7\x94\x9F\xE3\x82\x8C\xE3\x81\x9F\xE3\x81"
        "\x8B\xE3\x81\xA8\xE3\x82\x93\xE3\x81\xA8\xE8\xA6\x8B\xE5\xBD\x93\xE3"
        "\x81\x8C\xE3\x81\xA4\xE3\x81\x8B\xE3\x81\xAC\xE3\x80\x82\xE4\xBD\x95"
        "\xE3\x81\xA7\xE3\x82\x82\xE8\x96\x84\xE6\x9A\x97\xE3\x81\x84\xE3\x81"
        "\x98\xE3\x82\x81\xE3\x81\x98\xE3\x82\x81\xE3\x81\x97\xE3\x81\x9F\xE6"
        "\x89\x80\xE3\x81\xA7\xE3\x83\x8B\xE3\x83\xA3\xE3\x83\xBC\xE3\x83\x8B"
        "\xE3\x83\xA3\xE3\x83\xBC\xE6\xB3\xA3\xE3\x81\x84\xE3\x81\xA6\xE3\x81"
        "\x84\xE3\x81\x9F\xE4\xBA\x8B\xE3\x81\xA0\xE3\x81\x91\xE3\x81\xAF\xE8"
        "\xA8\x98\xE6\x86\xB6",
};

// ---- Accuracy -----------------------------------------------------------

static uint32_t g_units;          // unit ends compared by the last call
static uint32_t g_short_fills;    // runs the backend did not fill completely
static uint32_t g_worst_set, g_worst_line, g_worst_unit;

// One run: advances at every unit end against a whole-prefix measure of the
// same bytes. A run longer than one advances request is cut at the request
// cap, which none of the sets reaches.
static float check_run(const char *text, size_t len, WLX_Text_Style style,
                       uint32_t set, uint32_t line) {
    size_t ends[WLX_TEXT_ADVANCES_CHUNK];
    float adv[WLX_TEXT_ADVANCES_CHUNK];
    size_t n = 0, p = 0;
    while (p < len && n < (size_t)WLX_TEXT_ADVANCES_CHUNK) {
        p = wlx_text_unit_next(text, len, p);
        ends[n++] = p;
    }
    if (n == 0) return 0.0f;
    size_t filled = g_ctx.backend.measure_text_advances(text, ends[n - 1], style,
        ends, n, adv, g_ctx.backend.user);
    if (filled < n) g_short_fills++;
    float worst = 0.0f;
    for (size_t i = 0; i < filled; i++) {
        float w = 0.0f, h = 0.0f;
        g_ctx.backend.measure_text(text, ends[i], style, &w, &h, g_ctx.backend.user);
        float d = fabsf(adv[i] - w);
        if (d > worst) {
            worst = d;
            g_worst_set = set; g_worst_line = line; g_worst_unit = (uint32_t)i;
        }
        g_units++;
    }
    return worst;
}

// The worst difference, in px, between the backend's advances and its own
// whole-prefix measures over the three sets, in face `face` at `size` px.
// check_units, check_short_fills and check_worst_* describe the call.
__attribute__((export_name("check_accuracy")))
float check_accuracy(uint32_t face, int32_t size) {
    g_units = 0; g_short_fills = 0;
    g_worst_set = g_worst_line = g_worst_unit = 0;
    if (face >= CHECK_FACES || g_doc == NULL) return -1.0f;
    WLX_Text_Style style = { .font = g_faces[face], .font_size = size,
                             .color = { 0, 0, 0, 255 }, .spacing = 0 };
    float worst = 0.0f, d;
    const char *line = g_doc;
    for (uint32_t i = 0; i < (uint32_t)g_lines; i++) {
        size_t len = 0;
        while (line[len] != '\n' && line[len] != '\0') len++;
        d = check_run(line, len, style, 0, i);
        if (d > worst) worst = d;
        line += len + 1;
    }
    for (uint32_t i = 0; i < CHECK_COUNT(UI_SET); i++) {
        d = check_run(UI_SET[i], strlen(UI_SET[i]), style, 1, i);
        if (d > worst) worst = d;
    }
    for (uint32_t i = 0; i < CHECK_COUNT(MIXED_SET); i++) {
        d = check_run(MIXED_SET[i], strlen(MIXED_SET[i]), style, 2, i);
        if (d > worst) worst = d;
    }
    return worst;
}

__attribute__((export_name("check_units")))       uint32_t check_units(void)       { return g_units; }
__attribute__((export_name("check_short_fills"))) uint32_t check_short_fills(void) { return g_short_fills; }
__attribute__((export_name("check_worst_set")))   uint32_t check_worst_set(void)   { return g_worst_set; }
__attribute__((export_name("check_worst_line")))  uint32_t check_worst_line(void)  { return g_worst_line; }
__attribute__((export_name("check_worst_unit")))  uint32_t check_worst_unit(void)  { return g_worst_unit; }

// The whole-line width of every line of the three sets, in set order, for a
// driver comparing two runs (the same page at two pixel ratios). Returns the
// address of the widths; check_units gives their count. The measurement
// cache is cleared first, so every width is the host's answer.
#define CHECK_LINES_MAX (CHECK_LOG_LINES + 64u)
static float g_widths[CHECK_LINES_MAX];

__attribute__((export_name("check_widths")))
float *check_widths(uint32_t face, int32_t size) {
    g_units = 0;
    if (face >= CHECK_FACES || g_doc == NULL) return g_widths;
    WLX_Text_Style style = { .font = g_faces[face], .font_size = size,
                             .color = { 0, 0, 0, 255 }, .spacing = 0 };
    wlx_wasm_text_cache_clear();
    float h = 0.0f;
    const char *line = g_doc;
    for (uint32_t i = 0; i < (uint32_t)g_lines && g_units < CHECK_LINES_MAX; i++) {
        size_t len = 0;
        while (line[len] != '\n' && line[len] != '\0') len++;
        g_ctx.backend.measure_text(line, len, style, &g_widths[g_units++], &h,
                                         g_ctx.backend.user);
        line += len + 1;
    }
    for (uint32_t i = 0; i < CHECK_COUNT(UI_SET) && g_units < CHECK_LINES_MAX; i++)
        g_ctx.backend.measure_text(UI_SET[i], strlen(UI_SET[i]), style,
                                         &g_widths[g_units++], &h, g_ctx.backend.user);
    for (uint32_t i = 0; i < CHECK_COUNT(MIXED_SET) && g_units < CHECK_LINES_MAX; i++)
        g_ctx.backend.measure_text(MIXED_SET[i], strlen(MIXED_SET[i]), style,
                                         &g_widths[g_units++], &h, g_ctx.backend.user);
    return g_widths;
}

// The spacing a whole-string measure adds, against Raylib's model of one gap
// between characters: for each ASCII string below, its width at `spacing`
// less its width at 0 must be (n - 1) * spacing for its n characters.
// Returns the worst difference, in px, in face `face` at `size` px. The
// measurement cache is cleared first, so every width is the host's answer.
static const char *const SPACING_SET[] = {
    "a", "ab", "Hello, world", "0123456789", "AVATAR office fi", "x y  z", "ERROR [main]",
};

__attribute__((export_name("check_spacing")))
float check_spacing(uint32_t face, int32_t size, int32_t spacing) {
    if (face >= CHECK_FACES) return -1.0f;
    wlx_wasm_text_cache_clear();
    float worst = 0.0f;
    for (uint32_t i = 0; i < CHECK_COUNT(SPACING_SET); i++) {
        size_t n = strlen(SPACING_SET[i]);
        float w0 = 0.0f, ws = 0.0f, h = 0.0f;
        WLX_Text_Style style = { .font = g_faces[face], .font_size = size,
                                 .color = { 0, 0, 0, 255 }, .spacing = 0 };
        g_ctx.backend.measure_text(SPACING_SET[i], n, style, &w0, &h, g_ctx.backend.user);
        style.spacing = spacing;
        g_ctx.backend.measure_text(SPACING_SET[i], n, style, &ws, &h, g_ctx.backend.user);
        float d = (ws - w0) - (float)(n - 1) * (float)spacing;
        if (d < 0.0f) d = -d;
        if (d > worst) worst = d;
    }
    return worst;
}

// One width, for a driver that wants to measure a string itself.
__attribute__((export_name("check_measure")))
float check_measure(uint32_t face, int32_t size, const char *text, uint32_t len) {
    if (face >= CHECK_FACES) return -1.0f;
    WLX_Text_Style style = { .font = g_faces[face], .font_size = size,
                             .color = { 0, 0, 0, 255 }, .spacing = 0 };
    float w = 0.0f, h = 0.0f;
    g_ctx.backend.measure_text(text, len, style, &w, &h, g_ctx.backend.user);
    return w;
}

// ---- The editor scenario's colouring --------------------------------------
// Columns of a line: 0-22 the timestamp, 24-28 the level, the rest the text.

static WLX_Color level_span(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    size_t rel = q->offset - q->line_start;
    if (rel < 23) { *span_end = q->line_start + 23; return (WLX_Color){ 120, 120, 120, 255 }; }
    if (rel < 29 && q->line_start + 24 < q->length) {
        *span_end = q->line_start + 29;
        switch (q->text[q->line_start + 24]) {
        case 'E': return (WLX_Color){ 235, 90, 90, 255 };
        case 'W': return (WLX_Color){ 230, 180, 80, 255 };
        case 'D': return (WLX_Color){ 110, 150, 200, 255 };
        default:  return (WLX_Color){ 120, 200, 120, 255 };
        }
    }
    return (WLX_Color){0};      // the rest of the line, in the widget's colour
}

// ---- Exports ----------------------------------------------------------------

// CHECK_SHORTCUTS: one bit for each key init named that the host kept, the
// first in the lowest bit; the frames that read Ctrl+F; and the field's text.
static const WLX_Key_Code SHORTCUT_KEYS[] = {
    WLX_KEY_F, WLX_KEY_F3, WLX_KEY_A, WLX_KEY_C, WLX_KEY_X, WLX_KEY_V, WLX_KEY_NONE,
};
static uint32_t g_kept, g_find_presses;
static char     g_find[64];

__attribute__((export_name("check_kept")))         uint32_t check_kept(void)         { return g_kept; }
__attribute__((export_name("check_find_presses"))) uint32_t check_find_presses(void) { return g_find_presses; }
__attribute__((export_name("check_find_text")))    const char *check_find_text(void) { return g_find; }

// A key named after init.
__attribute__((export_name("check_keep_shortcut")))
uint32_t check_keep_shortcut(uint32_t key) {
    return wlx_wasm_keep_shortcut((WLX_Key_Code)key);
}

static void shortcuts_frame(void) {
    bool find = wlx_mod_command_down(&g_ctx) && wlx_is_key_pressed(&g_ctx, WLX_KEY_F);
    if (find) g_find_presses++;
    wlx_layout_begin(&g_ctx, 1, WLX_VERT, .padding = 8);
        wlx_inputbox(&g_ctx, "Find", g_find, sizeof g_find, .height = 32, .take_focus = find);
    wlx_layout_end(&g_ctx);
}

static char g_clip[64] = "field text", g_password[64] = "secret";

__attribute__((export_name("check_clip_text")))     const char *check_clip_text(void)     { return g_clip; }
// The input the last frame received, key presses and text included (the
// adapter fills them from its key queue, not from the host's block).
__attribute__((export_name("check_frame_input")))
const WLX_Input_State *check_frame_input(void) { return &g_ctx.input; }
__attribute__((export_name("check_clip_password"))) const char *check_clip_password(void) { return g_password; }

static void clipboard_frame(void) {
    wlx_layout_begin(&g_ctx, 3, WLX_VERT, .padding = 0, .gap = 0,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(40), WLX_SLOT_PX(40), WLX_SLOT_PX(40) });
        wlx_inputbox(&g_ctx, "Field", g_clip, sizeof g_clip);
        wlx_inputbox(&g_ctx, "Password", g_password, sizeof g_password, .password = true);
        if (wlx_button(&g_ctx, "Copy")) wlx_clipboard_set_text(&g_ctx, "from the button", 15);
    wlx_layout_end(&g_ctx);
}

// Called by the driver's page before the host calls wlx_wasm_init.
__attribute__((export_name("check_configure")))
void check_configure(uint32_t scenario, uint32_t face) {
    g_scenario = scenario;
    g_face = face < CHECK_FACES ? face : 0;
}

__attribute__((export_name("wlx_wasm_init")))
void wlx_wasm_init(void) {
    memset(&g_ctx, 0, sizeof g_ctx);
    memset(&g_pool, 0, sizeof g_pool);
    g_alloc = wlx_wasm_allocator(&g_pool);
    WLX_Arena_Pool_Config cfg = { .contiguous = NULL, .general = &g_alloc };
    wlx_context_set_allocators(&g_ctx, &cfg);
    wlx_context_init_wasm(&g_ctx);
    for (uint32_t i = 0; i < CHECK_FACES; i++) g_faces[i] = WLX_FONT_DEFAULT;
    if (g_scenario == CHECK_FONTS) {
        g_faces[1] = wlx_wasm_font_load("JetBrainsMono-Regular.ttf?delay=0.5");
        g_faces[3] = wlx_wasm_font_load("missing-font.ttf");
    } else if (CHECK_IS_FONTS(g_scenario)) {
        // A URL of its own per scenario: the browser caches the response,
        // and a cached face would end the hold before the driver acts.
        g_faces[1] = wlx_wasm_font_load(g_scenario == CHECK_FONTS_SCHEDULE
            ? "JetBrainsMono-Regular.ttf?delay=1.5&case=schedule"
            : "JetBrainsMono-Regular.ttf?delay=1.5&case=copy");
        g_faces[3] = wlx_wasm_font_load("missing-font.ttf");
    } else {
        g_faces[1] = wlx_wasm_font_load("JetBrainsMono-Regular.ttf");
    }
    if (g_scenario == CHECK_SHORTCUTS) {
        for (uint32_t i = 0; i < CHECK_COUNT(SHORTCUT_KEYS); i++)
            if (wlx_wasm_keep_shortcut(SHORTCUT_KEYS[i])) g_kept |= 1u << i;
    }
    if (g_scenario == CHECK_EDITOR) gen_doc(CHECK_DOC_BYTES, (size_t)-1);
    else gen_doc(CHECK_DOC_BYTES, CHECK_LOG_LINES);
    // Before its first frame the context asks for one at once.
    if (g_scenario == CHECK_FONTS_SCHEDULE) wlx_wasm_schedule_frame(&g_ctx);
}

// CHECK_FONTS: the width of "0" at 14 px in each face, as the first frame
// measured it, and the core's text environment generation.
static float g_first_widths[CHECK_FACES];

__attribute__((export_name("check_first_width")))
float check_first_width(uint32_t face) {
    return face < CHECK_FACES ? g_first_widths[face] : -1.0f;
}

__attribute__((export_name("check_text_env")))
uint32_t check_text_env(void) {
    return g_ctx.text_env_generation;
}

static void fonts_frame(void) {
    if (g_frames == 1) {
        WLX_Text_Style style = { .font_size = 14, .color = { 0, 0, 0, 255 } };
        for (uint32_t i = 0; i < CHECK_FACES; i++) {
            float h = 0.0f;
            style.font = g_faces[i];
            g_ctx.backend.measure_text("0", 1, style, &g_first_widths[i], &h,
                                             g_ctx.backend.user);
        }
    }
    if (g_frames == CHECK_LATE_FRAME)
        g_faces[2] = wlx_wasm_font_load("JetBrainsMono-Bold.ttf?delay=2");
    // Frames run back to back until the late load, then the loop rests.
    if (g_frames < CHECK_LATE_FRAME) wlx_request_frame(&g_ctx);

    wlx_layout_begin(&g_ctx, CHECK_FACES, WLX_VERT, .padding = 8, .gap = 4);
    for (uint32_t i = 0; i < CHECK_FACES; i++) {
        wlx_push_id(&g_ctx, (WLX_Id)i);
        wlx_label(&g_ctx, "The quick brown fox -> 0123456789", .height = 28,
                  .font = g_faces[i], .font_size = 18);
        wlx_pop_id(&g_ctx);
    }
    wlx_layout_end(&g_ctx);
}

// ---- CHECK_SHARED -----------------------------------------------------------

static char g_shared_text[2][64];   // the fields of rows 1 and 4
static uint32_t g_shared_at;        // the row holding the ring or the typing focus, 1-based; 0 none
static uint32_t g_shared_clicks;
static float g_shared_scroll[2];    // the scroll panel's offset and its range, as the last frame drew them

__attribute__((export_name("check_shared_focus")))  uint32_t check_shared_focus(void)  { return g_shared_at; }
__attribute__((export_name("check_shared_clicks"))) uint32_t check_shared_clicks(void) { return g_shared_clicks; }
__attribute__((export_name("check_shared_first")))  const char *check_shared_first(void) { return g_shared_text[0]; }
__attribute__((export_name("check_shared_last")))   const char *check_shared_last(void)  { return g_shared_text[1]; }
__attribute__((export_name("check_shared_scroll")))  float check_shared_scroll(void) { return g_shared_scroll[0]; }
__attribute__((export_name("check_shared_scroll_max"))) float check_shared_scroll_max(void) { return g_shared_scroll[1]; }
// Binds the context again, as an application that re-initialises it would:
// the host goes back to the zero claims until the next change is pushed.
__attribute__((export_name("check_shared_rebind"))) void check_shared_rebind(void) { wlx_context_init_wasm(&g_ctx); }

static void shared_frame(void) {
    static const char *names[4] = { "first", "one", "two", "last" };
    bool buttons_only = g_face == 1;
    wlx_layout_begin(&g_ctx, 5, WLX_VERT, .padding = 8, .gap = 6,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(36), WLX_SLOT_PX(36), WLX_SLOT_PX(36),
                                    WLX_SLOT_PX(36), WLX_SLOT_FLEX(1) });
    g_shared_at = 0;
    for (uint32_t i = 0; i < 4; i++) {
        // The ring's holder marks itself seen when it is queried.
        bool seen = g_ctx.interaction.focus_id_seen;
        bool typing = false;
        wlx_push_id(&g_ctx, (WLX_Id)(i + 1));
        if (!buttons_only && (i == 0 || i == 3)) {
            (void)wlx_inputbox(&g_ctx, NULL, g_shared_text[i == 0 ? 0 : 1], sizeof g_shared_text[0],
                .font_size = 14, .out_focused = &typing);
        } else if (buttons_only && i == 3) {
            wlx_label(&g_ctx, "a label, no stop", .font_size = 14);
        } else if (wlx_button(&g_ctx, names[i], .font_size = 14)) {
            g_shared_clicks++;
        }
        wlx_pop_id(&g_ctx);
        if (typing || (!seen && g_ctx.interaction.focus_id_seen)) g_shared_at = i + 1;
    }
    wlx_scroll_panel_begin(&g_ctx, 40 * 24.0f);
    g_shared_scroll[0] = wlx_scroll_panel_offset(&g_ctx);
    g_shared_scroll[1] = 40 * 24.0f - wlx_scroll_panel_viewport(&g_ctx).h;
    wlx_layout_begin(&g_ctx, 40, WLX_VERT, .padding = 0, .gap = 0);
    for (uint32_t i = 0; i < 40; i++) {
        char row[32];
        snprintf(row, sizeof row, "row %u", (unsigned)(i + 1));
        wlx_push_id(&g_ctx, (WLX_Id)(100 + i));
        wlx_label(&g_ctx, row, .height = 24, .font_size = 14);
        wlx_pop_id(&g_ctx);
    }
    wlx_layout_end(&g_ctx);
    wlx_scroll_panel_end(&g_ctx);
    wlx_layout_end(&g_ctx);
}

// ---- CHECK_SHAPES -----------------------------------------------------------

// The grid: a shape's row and a thickness's column. Each shape has a 40 px box
// 12 px inside its 64 px cell. tools/web_check.py (SHAPE_ROWS, SHAPE_THICK) has
// the same lists and reads the cells.
#define SHAPE_CELL 64.0f
static const float SHAPE_THICK[] = { 2.0f, 1.0f, 0.5f, 0.0f, -1.0f, 15.0f, 30.0f, 50.0f };

// Two textures of four bands, a red, a green, a blue and a yellow one from the top:
// a small one, and one with more pixels than the host keeps tinted copies of.
#define BAND_BIG_W 1025
#define BAND_BIG_H 1024
static uint8_t g_band_pixels[BAND_BIG_W * BAND_BIG_H * 4];
static WLX_Texture g_bands, g_bands_big;

static WLX_Texture bands_texture(int w, int h) {
    static const uint8_t band[4][3] = { { 200, 40, 40 }, { 40, 200, 40 }, { 40, 40, 200 }, { 200, 200, 40 } };
    for (int i = 0; i < w * h; i++) {
        const uint8_t *c = band[i / w * 4 / h];
        uint8_t *p = &g_band_pixels[i * 4];
        p[0] = c[0]; p[1] = c[1]; p[2] = c[2]; p[3] = 255;
    }
    return wlx_wasm_texture_create(g_band_pixels, w, h);
}

// The grid's fifth row, drawn first: a transform the host left behind would move
// the shapes. tools/web_check.py (TEXTURE_CELLS) says what each cell shows.
static void textures_row(void) {
    if (g_bands.handle == 0) {
        g_bands = bands_texture(16, 16);
        g_bands_big = bands_texture(BAND_BIG_W, BAND_BIG_H);
    }
    WLX_Rect big = { 0, 0, BAND_BIG_W, -BAND_BIG_H };
    WLX_Color tint = { 128, 255, 64, 255 };
    const struct { WLX_Texture t; WLX_Rect src; WLX_Color tint; } cells[] = {
        { g_bands,     { 0, 0, 16, 16 },  WLX_WHITE },
        { g_bands,     { 0, 0, 16, -16 }, WLX_WHITE },
        { g_bands,     { 0, 4, 16, -8 },  WLX_WHITE },
        { g_bands,     { 0, 0, 16, -16 }, tint },
        { g_bands,     { 0, 0, 16, -16 }, { 255, 255, 255, 128 } },
        { g_bands_big, big,               WLX_WHITE },
        { g_bands_big, big,               tint },
    };
    for (uint32_t i = 0; i < CHECK_COUNT(cells); i++) {
        WLX_Rect dst = { (float)i * SHAPE_CELL + 12.0f, 4.0f * SHAPE_CELL + 12.0f, 40, 40 };
        wlx_draw_texture(&g_ctx, cells[i].t, cells[i].src, dst, cells[i].tint);
    }
}

static void shapes_frame(float width, float height) {
    WLX_Color white = { 255, 255, 255, 255 };
    wlx_draw_rect(&g_ctx, (WLX_Rect){ 0, 0, width, height }, (WLX_Color){ 0, 0, 0, 255 });
    textures_row();
    for (uint32_t i = 0; i < CHECK_COUNT(SHAPE_THICK); i++) {
        float t = SHAPE_THICK[i], x = (float)i * SHAPE_CELL + 12.0f;
        wlx_draw_rect_lines(&g_ctx, (WLX_Rect){ x, 12, 40, 40 }, t, white);
        wlx_draw_rect_rounded_lines(&g_ctx, (WLX_Rect){ x, 76, 40, 40 }, 0.5f, 16, t, white);
        wlx_draw_rect_rounded_lines(&g_ctx, (WLX_Rect){ x, 140, 40, 40 }, 1.0f, 16, t, white);
        // A line lies on both sides of its y: on whole rows at 1 px and at 2.
        float y = t > 1.0f ? 224.0f : 224.5f;
        if (t <= 2.0f) wlx_draw_line(&g_ctx, x, y, x + 40, y, t, white);
        // A corner of 5 px, a third of the 15 px stroke.
        wlx_draw_rect_rounded_lines(&g_ctx, (WLX_Rect){ x, 332, 40, 40 }, 0.25f, 16, t, white);
    }
    // Beside the textures: a roundness below 0 is a square box. The canvas throws
    // on a negative radius, and the frame would end here.
    wlx_draw_rect_rounded(&g_ctx, (WLX_Rect){ 7.0f * SHAPE_CELL + 12.0f, 4.0f * SHAPE_CELL + 12.0f, 40, 40 }, -0.5f, 16, white);
}

__attribute__((export_name("wlx_wasm_frame")))
void wlx_wasm_frame(float width, float height) {
    WLX_Rect root = { 0, 0, width, height };
    wlx_begin(&g_ctx, root, wlx_process_wasm_input);
    g_ctx.backend.draw_rect(root, g_ctx.theme->background, g_ctx.backend.user);
    g_frames++;

    if (g_scenario == CHECK_EDITOR) {
        wlx_layout_begin(&g_ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
            .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(28), WLX_SLOT_FLEX(1) });
            char text[96];
            snprintf(text, sizeof text, "%d MiB, %d lines",
                     (int)(CHECK_DOC_BYTES >> 20), (int)g_lines);
            wlx_label(&g_ctx, text, .height = 28, .font_size = 14);
            (void)wlx_editor(&g_ctx, NULL, g_doc, g_cap, &g_len,
                .font = g_faces[g_face], .font_size = 14, .line_numbers = true,
                .content_padding = 4, .read_only = true, .wrap = false,
                .span_color = level_span, .id = "log");
        wlx_layout_end(&g_ctx);
    } else if (CHECK_IS_FONTS(g_scenario)) {
        fonts_frame();
    } else if (g_scenario == CHECK_SHORTCUTS) {
        shortcuts_frame();
    } else if (g_scenario == CHECK_CLIPBOARD) {
        clipboard_frame();
    } else if (g_scenario == CHECK_SHARED) {
        shared_frame();
    } else if (g_scenario == CHECK_SHAPES) {
        shapes_frame(width, height);
    }

    wlx_end(&g_ctx);
    wlx_wasm_schedule_frame(&g_ctx);
}

// Pool counters, as the published modules export them.
__attribute__((export_name("wlx_wasm_pool_stats")))
void wlx_wasm_pool_stats(size_t *out, size_t out_len) {
    size_t values[5] = { g_pool.alloc_count, g_pool.reuse_count, g_pool.free_count,
                         g_pool.bytes_in_use, g_pool.high_water };
    if (out == NULL) return;
    if (out_len > 5) out_len = 5;
    for (size_t i = 0; i < out_len; i++) out[i] = values[i];
}

__attribute__((export_name("check_frames")))    uint32_t check_frames(void)    { return g_frames; }
__attribute__((export_name("check_doc_lines"))) uint32_t check_doc_lines(void) { return (uint32_t)g_lines; }
