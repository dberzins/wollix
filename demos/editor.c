// editor.c - wlx_editor demo: a windowed text editor over a caller-owned
// flat buffer. Generates synthetic documents (press 1 = ~100 KB, 2 = ~10 MB /
// 1,000,000 lines, 3 = one multi-megabyte hard line) or loads a file passed
// as argv[1]; W toggles wrapped mode. Frame cost stays O(viewport) whatever
// the document size. The status line reads the caret, the selection and the
// visible lines from the editor (.out_view). Ctrl+F opens a find field and puts
// the focus in it, Escape closes it and gives the focus back to the editor
// (.take_focus). F3 goes to the next match, or to the next long line when there
// is nothing to find, selected and centred (.request), and marks it
// (.span_back_color): an editor without the focus does not draw its selection,
// but it does draw the mark. The loop waits between frames
// (wlx_raylib_wait_frame), so an untouched window costs nothing; F2 asks for
// every frame instead (wlx_request_frame) and shows the frame rate.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <raylib.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_raylib.h"
#include "wollix_editor.h"

#define WINDOW_WIDTH 1000
#define WINDOW_HEIGHT 700
#define TARGET_FPS 60

// Document buffer: caller-owned, explicit length in/out. Headroom above the
// generated size leaves room for edits.
#define DOC_HEADROOM (1u << 20)

static char *doc_buf = NULL;
static size_t doc_cap = 0;
static size_t doc_len = 0;
static uint32_t doc_revision = 0;
static bool wrap_mode = false;
static WLX_Editor_View view;    // where the caret is and what shows, from the last frame
static WLX_Editor_Request go;   // where F3 asks to go; the editor zeroes it once there
static size_t mark_start, mark_end;  // what F3 found; equal: none
static char find_text[64];
static bool finding, find_focused;      // the find field shows, and is typed in
static bool focus_find, focus_editor;   // which of the two gets the focus next
static bool wait_mode = true;   // false: ask for every frame, as an animation would
static double rate_from = 0.0;  // when the loop last switched between waiting and not

// The buffer holds other text: the editor rebuilds its line index when the
// revision moves, and the mark's offsets mean nothing in the new text.
static void document_replaced(void) {
    doc_revision++;
    mark_start = mark_end = 0;
}

// Generate target_lines synthetic lines (~11 bytes each). Every 1000th line
// gets a long tail so horizontal scrolling has something to reach.
static void generate_document(size_t target_lines) {
    size_t approx = target_lines * 12 + (target_lines / 1000 + 1) * 512;
    size_t cap = approx + DOC_HEADROOM;
    char *buf = (char *)realloc(doc_buf, cap);
    if (buf == NULL) return;
    doc_buf = buf;
    doc_cap = cap;

    size_t off = 0;
    for (size_t i = 0; i < target_lines; i++) {
        off += (size_t)snprintf(buf + off, cap - off, "%06zu abc", i + 1);
        if (i % 1000 == 999) {
            size_t tail = 500;
            if (off + tail + 1 < cap) {
                memset(buf + off, '-', tail);
                off += tail;
            }
        }
        buf[off++] = '\n';
    }
    buf[off] = '\0';
    doc_len = off;
    document_replaced();
    printf("generated %zu lines, %zu bytes\n", target_lines, doc_len);
}

// One hard line of several megabytes: the wrapped mode lays it out a piece at a
// time, the no-wrap mode scrolls into it horizontally.
static void generate_mega_line(size_t target_bytes) {
    size_t cap = target_bytes + DOC_HEADROOM;
    char *buf = (char *)realloc(doc_buf, cap);
    if (buf == NULL) return;
    doc_buf = buf;
    doc_cap = cap;

    size_t off = 0;
    while (off + 8 < target_bytes) {
        off += (size_t)snprintf(buf + off, cap - off, "%07zu ", off);
    }
    buf[off++] = '\n';
    buf[off] = '\0';
    doc_len = off;
    document_replaced();
    printf("generated one %zu-byte line\n", doc_len);
}

// The next line after the caret's of LONG_LINE bytes or more, going round at
// the document's end.
#define LONG_LINE 200
static bool find_long_line(size_t *start, size_t *end) {
    if (doc_len == 0) return false;
    // Last frame's offset: a document swapped in since may be shorter.
    size_t line = view.line_start <= doc_len ? view.line_start : 0;
    for (bool round = false;;) {
        const char *newline = (const char *)memchr(doc_buf + line, '\n', doc_len - line);
        size_t next = newline != NULL ? (size_t)(newline - doc_buf) + 1 : doc_len;
        if (next >= doc_len) {
            if (round) return false;
            round = true;
            next = 0;
        }
        newline = (const char *)memchr(doc_buf + next, '\n', doc_len - next);
        size_t stop = newline != NULL ? (size_t)(newline - doc_buf) : doc_len;
        if (stop - next >= LONG_LINE) {
            *start = next;
            *end = stop;
            return true;
        }
        line = next;
    }
}

// The next match for the find field's text after the caret, going round at the
// document's end.
static bool find_match(size_t *start, size_t *end) {
    size_t n = strlen(find_text), at = view.cursor;
    for (size_t left = doc_len; n > 0 && left > 0; left--) {
        at = at + 1 < doc_len ? at + 1 : 0;
        if (doc_len - at < n || memcmp(doc_buf + at, find_text, n) != 0) continue;
        *start = at;
        *end = at + n;
        return true;
    }
    return false;
}

// The editor's background callback: the marked text, and nothing around it.
static WLX_Color mark_back(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    if (mark_start >= q->limit || mark_end <= q->offset) return (WLX_Color){0};
    if (mark_start > q->offset) {   // the text before the mark
        *span_end = mark_start;
        return (WLX_Color){0};
    }
    if (mark_end < q->limit) *span_end = mark_end;
    return (WLX_Color){ 230, 170, 0, 90 };
}

static void load_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) { printf("cannot open %s\n", path); return; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 0) { fclose(f); return; }
    size_t cap = (size_t)size + DOC_HEADROOM;
    char *buf = (char *)realloc(doc_buf, cap);
    if (buf == NULL) { fclose(f); return; }
    doc_buf = buf;
    doc_cap = cap;
    doc_len = fread(buf, 1, (size_t)size, f);
    buf[doc_len] = '\0';
    fclose(f);
    document_replaced();
    printf("loaded %s: %zu bytes\n", path, doc_len);
}

int main(int argc, char **argv) {
    printf("Wollix Editor Demo\n");
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Wollix Editor Demo");
    SetTargetFPS(TARGET_FPS);

    WLX_Context *ctx = malloc(sizeof(*ctx));
    memset(ctx, 0, sizeof(*ctx));
    wlx_context_init_raylib(ctx);

    if (argc > 1) {
        load_file(argv[1]);
    } else {
        generate_document(10000);
    }

    while (!WindowShouldClose()) {
        // Document switches (outside the widget = external mutation, so the
        // revision bump tells the editor to rebuild its line index).
        // In the find field these keys are text.
        if (!find_focused) {
            if (IsKeyPressed(KEY_ONE)) generate_document(10000);     // ~100 KB
            if (IsKeyPressed(KEY_TWO)) generate_document(1000000);   // ~10 MB / 1M lines
            if (IsKeyPressed(KEY_THREE)) generate_mega_line(4u << 20); // one ~4 MB line
            if (IsKeyPressed(KEY_W)) wrap_mode = !wrap_mode;
        }
        size_t start, end;
        if (IsKeyPressed(KEY_F3) && (finding && find_text[0] != '\0'
                ? find_match(&start, &end) : find_long_line(&start, &end))) {
            mark_start = start;
            mark_end = end;
            go = (WLX_Editor_Request){
                .select = true, .anchor = end, .cursor = start,
                .reveal = WLX_EDITOR_REVEAL_CENTER,
                .offset = start, .offset_end = end,
            };
        }
        if (IsKeyPressed(KEY_F2)) {
            wait_mode = !wait_mode;
            rate_from = GetTime();
        }

        WLX_Rect wlx_root = wlx_raylib_root_rect();

        float w = wlx_root.w;
        float h = wlx_root.h;
        WLX_Rect r = { .x = 0, .y = 0, .w = w, .h = h };

        wlx_begin(ctx, r, wlx_process_raylib_input);
            // The focus moves in the frame after the one that asks, so the
            // Escape that closes the field is not the editor's as well.
            if (wlx_mod_command_down(ctx) && wlx_is_key_pressed(ctx, WLX_KEY_F)) {
                finding = focus_find = true;
            } else if (finding && wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE)) {
                finding = find_focused = false;
                focus_editor = true;
            }
            SetExitKey(finding ? KEY_NULL : KEY_ESCAPE);  // Escape alone closes the window

            BeginDrawing();
                ClearBackground(ctx->theme->background);

                wlx_layout_begin(ctx, 4, WLX_VERT,
                    .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(30), WLX_SLOT_PX(finding ? 40 : 26),
                                                WLX_SLOT_FLEX(1), WLX_SLOT_PX(24) });

                    // A loop that waits has no frame rate to show; the
                    // readout is for the continuous loop. GetFPS averages
                    // the samples it took over about the last half second
                    // and takes one only when it is called, so it is called
                    // on every frame and read once the loop has drawn every
                    // frame for a second: before that its history still
                    // holds the waits, or nothing.
                    int fps = GetFPS();
                    char rate[32];
                    if (wait_mode || GetTime() - rate_from < 1.0) snprintf(rate, sizeof(rate), "-- fps");
                    else snprintf(rate, sizeof(rate), "%d fps", fps);
                    char header[256];
                    snprintf(header, sizeof(header),
                        "editor: %zu bytes | %s | wrap %s (W) | 1 = 100 KB, 2 = 10 MB, 3 = mega-line, wheel / shift+wheel / PgUp / PgDn",
                        doc_len, rate, wrap_mode ? "on" : "off");
                    wlx_label(ctx, header, .font_size = 18,
                        .back_color = ctx->theme->background, .content_align = WLX_LEFT);

                    if (finding) {
                        wlx_inputbox(ctx, "Find (F3: next, Escape: close)", find_text, sizeof(find_text),
                            .font_size = 18, .take_focus = focus_find, .out_focused = &find_focused);
                        focus_find = false;
                    } else {
                        char hint[200];
                        snprintf(hint, sizeof(hint), "%s+F: find | F3: next long line | %s | %s",
                            wlx_command_is_super(ctx) ? "Cmd" : "Ctrl",
                            wrap_mode
                                ? "wrapped rows; the vertical thumb maps hard lines (approximate)"
                                : "drag the scrollbars; the vertical thumb is exact from the line count",
                            wait_mode
                                ? "F2: waiting when idle"
                                : "F2: drawing every frame");
                        wlx_label(ctx, hint,
                            .font_size = 14, .back_color = ctx->theme->background, .content_align = WLX_LEFT);
                    }

                    if (doc_buf != NULL) {
                        bool edited = wlx_editor(ctx, NULL, doc_buf, doc_cap, &doc_len,
                            .font_size = 18, .revision = doc_revision,
                            .wrap = wrap_mode, .line_numbers = wrap_mode,
                            .out_view = &view, .request = &go,
                            .span_back_color = mark_back, .take_focus = focus_editor);
                        focus_editor = false;
                        if (edited) mark_start = mark_end = 0;   // out of date too
                    }

                    // This frame's, since the label comes after the editor.
                    char status[160];
                    size_t selected = view.cursor > view.anchor
                        ? view.cursor - view.anchor : view.anchor - view.cursor;
                    snprintf(status, sizeof(status),
                        "line %zu of %zu, byte %zu | %zu bytes selected | showing lines %zu to %zu",
                        view.line + 1, view.line_count, view.cursor - view.line_start + 1,
                        selected, view.first_visible + 1, view.last_visible + 1);
                    wlx_label(ctx, status,
                        .font_size = 14, .back_color = ctx->theme->background, .content_align = WLX_LEFT);

                wlx_layout_end(ctx);

        // The frame rate readout changes by itself, so while it shows the
        // demo asks for the next frame, on every frame.
        if (!wait_mode) wlx_request_frame(ctx);

        wlx_end(ctx);
            EndDrawing();

        // Wait here until input arrives, the caret is due to blink or a
        // frame was asked for.
        wlx_raylib_wait_frame(ctx);
    }

    CloseWindow();
    wlx_context_destroy(ctx);
    free(ctx);
    free(doc_buf);
    return 0;
}
