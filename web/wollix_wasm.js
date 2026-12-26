// wollix_wasm.js - JS host for the wollix bare-wasm32 backend.
// Loads a .wasm module, provides Canvas 2D rendering imports, handles input,
// and drives the frame loop with requestAnimationFrame. An application that
// schedules its frames (wlx_wasm_schedule_frame) gets one only when it asked
// for one or input arrived; any other application gets one on every tick.
//
// Usage: <script type="module" src="wollix_wasm.js"></script>
//        with a <canvas id="wlx-canvas"> in the page.

// The module to load. Defaults to the gallery; a host page can point the same
// JS host at another build by setting window.WLX_WASM_FILE or a ?wasm= query
// param before this module runs (used by the dashboard site).
const WASM_FILE =
    (typeof window !== "undefined" && window.WLX_WASM_FILE) ||
    (typeof location !== "undefined" &&
        new URLSearchParams(location.search).get("wasm")) ||
    "gallery.wasm";
const CANVAS_ID = "wlx-canvas";
const TARGET_FPS = 60; // 0 = uncapped (tracks monitor refresh rate)

const TINT_CACHE_PIXEL_BUDGET = 8 * 1024 * 1024;
const TINT_LARGE_TEXTURE_PIXEL_THRESHOLD = 1024 * 1024;
const TINT_FILTER_PROBE_RGB = 0x7F7F7F;

// ============================================================================
// WLX_Input_State layout (must match C struct on wasm32)
// ============================================================================

// Byte offsets into WLX_Input_State. These MUST track the C struct layout in
// wollix.h, grouped mouse, wheel, keys, committed text, composition:
// WLX_KEY_COUNT sizes the keys_* arrays, so adding keycodes shifts every
// field after keys_down. wollix_wasm.h static-asserts the same offsets, so a
// mismatch fails the wasm build rather than the demo; the struct, the
// asserts and this table change in one commit.
export const INPUT_OFFSETS = {
    mouse_x:              0,   // int32
    mouse_y:              4,   // int32
    mouse_down:           8,   // bool (uint8)
    mouse_clicked:        9,   // bool (uint8)
    mouse_right_down:     10,  // bool (uint8)
    mouse_right_clicked:  11,  // bool (uint8)
    mouse_middle_down:    12,  // bool (uint8)
    mouse_middle_clicked: 13,  // bool (uint8)
    command_is_super:     14,  // bool (uint8)
    keyboard_away:        15,  // bool (uint8): the application does not have the keyboard
    wheel_delta:          16,  // float32 (vertical detents, positive = up)
    wheel_delta_x:        20,  // float32 (horizontal detents)
    keys_down:            24,  // bool[64]
    keys_pressed:         88,  // bool[64]
    keys_repeated:        152, // bool[64]
    modifiers:            216, // uint32 (4-byte aligned)
    text_input:           220, // char[128] (INPUT_TEXT_BYTES)
    preedit:              348, // char[128] (INPUT_PREEDIT_BYTES): the composition string, state not stream
    preedit_cursor:       476, // int32 (codepoints into preedit, -1 unknown)
    preedit_sel_len:      480, // int32 (codepoints, -1 unknown)
};
// Byte capacities of the two text channels, NUL included (WLX_INPUT_TEXT_BYTES,
// WLX_INPUT_PREEDIT_BYTES in wollix.h; wollix_wasm.h asserts both).
const INPUT_TEXT_BYTES = 128;
// Presses the module's key queue holds (WLX_KEY_QUEUE_PRESSES in wollix.h): no
// burst needs more frames than that to run.
const KEY_QUEUE_FRAMES = 64;
const INPUT_PREEDIT_BYTES = 128;
export const WLX_KEY_COUNT = 64;

// DOM wheel deltas arrive in pixels (deltaMode 0), lines (1), or pages (2).
// The input contract carries float detents (1.0 = one notch); these divisors
// convert each mode to detents without quantizing trackpad fractions.
const WHEEL_PIXELS_PER_DETENT = 100;
const WHEEL_LINES_PER_DETENT  = 3;

// WLX_Key_Mod bit flags (must match wollix.h)
export const WLX_MOD = { SHIFT: 1 << 0, CTRL: 1 << 1, ALT: 1 << 2, SUPER: 1 << 3 };

// The input claims' bits (WLX_WASM_CLAIM_* in wollix_wasm.h), by the names
// decodeClaims gives them.
const CLAIM_BITS = {
    tab: 1 << 0, shiftTab: 1 << 1,
    wheelUp: 1 << 2, wheelDown: 1 << 3, wheelLeft: 1 << 4, wheelRight: 1 << 5,
};

// WLX_Key_Code enum values (must match wollix.h)
export const WLX_KEY = {
    NONE: 0, ESCAPE: 1, ENTER: 2, BACKSPACE: 3, TAB: 4, SPACE: 5,
    LEFT: 6, RIGHT: 7, UP: 8, DOWN: 9,
    A: 10, B: 11, C: 12, D: 13, E: 14, F: 15, G: 16, H: 17,
    I: 18, J: 19, K: 20, L: 21, M: 22, N: 23, O: 24, P: 25,
    Q: 26, R: 27, S: 28, T: 29, U: 30, V: 31, W: 32, X: 33,
    Y: 34, Z: 35,
    0: 36, 1: 37, 2: 38, 3: 39, 4: 40, 5: 41, 6: 42, 7: 43, 8: 44, 9: 45,
    DELETE: 46, HOME: 47, END: 48, PAGE_UP: 49, PAGE_DOWN: 50,
    F1: 51, F2: 52, F3: 53, F4: 54, F5: 55, F6: 56,
    F7: 57, F8: 58, F9: 59, F10: 60, F11: 61, F12: 62,
    INSERT: 63,
};

// Map DOM KeyboardEvent.code to WLX_Key_Code
const KEY_MAP = {
    Escape: WLX_KEY.ESCAPE, Enter: WLX_KEY.ENTER,
    Backspace: WLX_KEY.BACKSPACE, Tab: WLX_KEY.TAB, Space: WLX_KEY.SPACE,
    ArrowLeft: WLX_KEY.LEFT, ArrowRight: WLX_KEY.RIGHT,
    ArrowUp: WLX_KEY.UP, ArrowDown: WLX_KEY.DOWN,
    KeyA: WLX_KEY.A, KeyB: WLX_KEY.B, KeyC: WLX_KEY.C, KeyD: WLX_KEY.D,
    KeyE: WLX_KEY.E, KeyF: WLX_KEY.F, KeyG: WLX_KEY.G, KeyH: WLX_KEY.H,
    KeyI: WLX_KEY.I, KeyJ: WLX_KEY.J, KeyK: WLX_KEY.K, KeyL: WLX_KEY.L,
    KeyM: WLX_KEY.M, KeyN: WLX_KEY.N, KeyO: WLX_KEY.O, KeyP: WLX_KEY.P,
    KeyQ: WLX_KEY.Q, KeyR: WLX_KEY.R, KeyS: WLX_KEY.S, KeyT: WLX_KEY.T,
    KeyU: WLX_KEY.U, KeyV: WLX_KEY.V, KeyW: WLX_KEY.W, KeyX: WLX_KEY.X,
    KeyY: WLX_KEY.Y, KeyZ: WLX_KEY.Z,
    Digit0: WLX_KEY[0], Digit1: WLX_KEY[1], Digit2: WLX_KEY[2],
    Digit3: WLX_KEY[3], Digit4: WLX_KEY[4], Digit5: WLX_KEY[5],
    Digit6: WLX_KEY[6], Digit7: WLX_KEY[7], Digit8: WLX_KEY[8],
    Digit9: WLX_KEY[9],
    Delete: WLX_KEY.DELETE, Home: WLX_KEY.HOME, End: WLX_KEY.END,
    PageUp: WLX_KEY.PAGE_UP, PageDown: WLX_KEY.PAGE_DOWN,
    F1: WLX_KEY.F1, F2: WLX_KEY.F2, F3: WLX_KEY.F3, F4: WLX_KEY.F4,
    F5: WLX_KEY.F5, F6: WLX_KEY.F6, F7: WLX_KEY.F7, F8: WLX_KEY.F8,
    F9: WLX_KEY.F9, F10: WLX_KEY.F10, F11: WLX_KEY.F11, F12: WLX_KEY.F12,
    Insert: WLX_KEY.INSERT,
};

// F-keys are recorded for the widget but not preventDefault'd: F5 reload, F11
// fullscreen and F12 devtools keep their browser meaning, unless the
// application names the key (createShortcutList).
const BROWSER_OWNED_KEYS = new Set([
    WLX_KEY.F1, WLX_KEY.F2, WLX_KEY.F3, WLX_KEY.F4, WLX_KEY.F5, WLX_KEY.F6,
    WLX_KEY.F7, WLX_KEY.F8, WLX_KEY.F9, WLX_KEY.F10, WLX_KEY.F11, WLX_KEY.F12,
]);

// ============================================================================
// Helpers
// ============================================================================

const decoder = new TextDecoder("utf-8");
const encoder = new TextEncoder();

// Largest offset <= pos that does not point at a UTF-8 continuation byte,
// as the core's wlx_utf8_floor: a cut there never splits a sequence.
function utf8Floor(bytes, pos) {
    while (pos > 0 && (bytes[pos] & 0xC0) === 0x80) pos--;
    return pos;
}

function unpackColor(rgba) {
    return {
        r: (rgba >>> 24) & 0xFF,
        g: (rgba >>> 16) & 0xFF,
        b: (rgba >>>  8) & 0xFF,
        a: (rgba >>>  0) & 0xFF,
    };
}

function cssColor(rgba) {
    const c = unpackColor(rgba);
    return `rgba(${c.r},${c.g},${c.b},${c.a / 255})`;
}

function packTintKey(r, g, b) {
    return (r << 16) | (g << 8) | b;
}

function buildTintFilterUrl(r, g, b) {
    const fr = r / 255;
    const fg = g / 255;
    const fb = b / 255;
    const matrix =
        `${fr} 0 0 0 0 ` +
        `0 ${fg} 0 0 0 ` +
        `0 0 ${fb} 0 0 ` +
        `0 0 0 1 0`;
    const svg =
        '<svg xmlns="http://www.w3.org/2000/svg">' +
          '<filter id="t" color-interpolation-filters="sRGB">' +
            `<feColorMatrix values="${matrix}"/>` +
          '</filter>' +
        '</svg>';
    return 'data:image/svg+xml;utf8,' + encodeURIComponent(svg) + '#t';
}

// OffscreenCanvas is missing on Safari < 16.4. Fall back to a detached
// <canvas> element with the same draw semantics.
const HAS_OFFSCREEN_CANVAS = typeof OffscreenCanvas !== "undefined";

function createTextureCanvas(width, height) {
    if (HAS_OFFSCREEN_CANVAS) {
        return new OffscreenCanvas(width, height);
    }
    const canvas = document.createElement("canvas");
    canvas.width = width;
    canvas.height = height;
    return canvas;
}

// One-shot detection that Canvas2D `ctx.filter` honors an inline SVG
// `feColorMatrix` reference. Browsers without filter support assign silently
// and leave pixels untouched; we readback a known-zeroed channel to confirm.
function probeCtxFilterSupported() {
    try {
        const r = (TINT_FILTER_PROBE_RGB >>> 16) & 0xFF;
        const g = (TINT_FILTER_PROBE_RGB >>>  8) & 0xFF;
        const b = (TINT_FILTER_PROBE_RGB >>>  0) & 0xFF;

        const src = createTextureCanvas(1, 1);
        const srcCtx = src.getContext("2d");
        if (!srcCtx) return false;
        srcCtx.fillStyle = `rgb(${r},${g},${b})`;
        srcCtx.fillRect(0, 0, 1, 1);

        const dst = createTextureCanvas(1, 1);
        const dstCtx = dst.getContext("2d");
        if (!dstCtx) return false;

        const svg =
            '<svg xmlns="http://www.w3.org/2000/svg">' +
              '<filter id="t" color-interpolation-filters="sRGB">' +
                '<feColorMatrix values="0 0 0 0 0  0 1 0 0 0  0 0 1 0 0  0 0 0 1 0"/>' +
              '</filter>' +
            '</svg>';
        const url = 'data:image/svg+xml;utf8,' + encodeURIComponent(svg) + '#t';

        dstCtx.save();
        dstCtx.filter = `url("${url}")`;
        dstCtx.drawImage(src, 0, 0);
        dstCtx.restore();

        const px = dstCtx.getImageData(0, 0, 1, 1).data;
        return px[0] === 0;
    } catch (_e) {
        return false;
    }
}

// ============================================================================
// Testable pieces: no page state, no DOM. tests/web_host.test.mjs runs them
// under node --test.
// ============================================================================

// A width the classifier tolerates between a whole-run measure and the sum
// of its units' widths before it falls back to prefix measures.
const CLASSIFY_TOLERANCE = 0.01;   // px

// Word split restarts a word that reaches this many units at the next
// boundary between two ASCII units, so an ASCII run without spaces is
// measured in linear time.
const WORD_UNITS_MAX = 32;

// The advances algorithm of the measure_text_advances import (its comment
// there gives the rules): fills out[i] with the advance at ends[i] of the
// run bytes[start .. start + len), and returns the count filled. m supplies
// the face: additive (the per-unit table holds), asciiWidth(byte),
// unitWidth(unit) and measure(string), the canvas measure.
export function fillAdvances(bytes, start, len, ends, unitCount, out, m) {
    let x = 0;
    let prev = 0;
    if (m.additive) {
        // The decoded units by index, kept for the check below;
        // null while the run is all ASCII.
        let others = null;
        for (let i = 0; i < unitCount; i++) {
            const e = ends[i];
            if (e > prev && e <= len) {
                const b = bytes[start + prev];
                if (e - prev === 1 && b < 0x80) {
                    x += m.asciiWidth(b);
                } else {
                    const unit = decoder.decode(bytes.subarray(start + prev, start + e));
                    if (others === null) others = [];
                    others[i] = unit;
                    x += m.unitWidth(unit);
                }
                prev = e;
            }
            out[i] = x;
        }
        if (others === null) return unitCount;
        const parts = new Array(unitCount);
        prev = 0;
        for (let i = 0; i < unitCount; i++) {
            const e = ends[i];
            if (e > prev && e <= len) {
                parts[i] = others[i] !== undefined
                    ? others[i] : String.fromCharCode(bytes[start + prev]);
                prev = e;
            } else {
                parts[i] = "";
            }
        }
        if (Math.abs(m.measure(parts.join("")) - x) <= CLASSIFY_TOLERANCE) {
            return unitCount;
        }
        let prefix = "";
        let w = 0;
        for (let i = 0; i < unitCount; i++) {
            if (parts[i] !== "") {
                prefix += parts[i];
                w = m.measure(prefix);
            }
            out[i] = w;
        }
        return unitCount;
    }
    let base = 0;
    let word = "";
    let wordUnits = 0;
    let prevAscii = false;      // the word's last unit is ASCII
    for (let i = 0; i < unitCount; i++) {
        const e = ends[i];
        if (e > prev && e <= len) {
            const b = bytes[start + prev];
            const ascii = e - prev === 1 && b < 0x80;
            if (ascii && b === 0x20) {
                x += m.asciiWidth(0x20);
                base = x;
                word = "";
                wordUnits = 0;
                prevAscii = false;
            } else {
                if (wordUnits >= WORD_UNITS_MAX && ascii && prevAscii) {
                    base = x;
                    word = "";
                    wordUnits = 0;
                }
                prevAscii = ascii;
                word += ascii
                    ? String.fromCharCode(b)
                    : decoder.decode(bytes.subarray(start + prev, start + e));
                wordUnits++;
                x = base + m.measure(word);
            }
            prev = e;
        }
        out[i] = x;
    }
    return unitCount;
}

// Writes the host's input record into the module's WLX_Input_State at base
// in buffer (the module's memory), then resets the per-frame fields: the
// click edges are a button down this frame and up the last, the wheel and
// the key press and repeat arrays clear, and the committed text empties.
// The committed text and the composition are NUL-terminated UTF-8 cut at
// the last sequence boundary that fits their field (the commit-stream rule:
// the prefix of a burst lands, the rest drops); the rest of a field is
// zeroed.
export function writeInputState(buffer, base, input) {
    const i32 = new Int32Array(buffer);
    const u8  = new Uint8Array(buffer);
    const f32 = new Float32Array(buffer);
    const u32 = new Uint32Array(buffer);

    i32[(base + INPUT_OFFSETS.mouse_x) >> 2] = input.mouseX;
    i32[(base + INPUT_OFFSETS.mouse_y) >> 2] = input.mouseY;

    u8[base + INPUT_OFFSETS.mouse_down]    = input.mouseDown ? 1 : 0;
    u8[base + INPUT_OFFSETS.mouse_clicked] =
        (input.mouseDown && !input.prevMouseDown) ? 1 : 0;
    u8[base + INPUT_OFFSETS.mouse_right_down]     = input.rightDown ? 1 : 0;
    u8[base + INPUT_OFFSETS.mouse_right_clicked]  =
        (input.rightDown && !input.prevRightDown) ? 1 : 0;
    u8[base + INPUT_OFFSETS.mouse_middle_down]    = input.middleDown ? 1 : 0;
    u8[base + INPUT_OFFSETS.mouse_middle_clicked] =
        (input.middleDown && !input.prevMiddleDown) ? 1 : 0;
    u8[base + INPUT_OFFSETS.command_is_super] = input.commandIsSuper ? 1 : 0;
    u8[base + INPUT_OFFSETS.keyboard_away] = input.keyboardAway ? 1 : 0;

    f32[(base + INPUT_OFFSETS.wheel_delta) >> 2]   = input.wheelDelta;
    f32[(base + INPUT_OFFSETS.wheel_delta_x) >> 2] = input.wheelDeltaX;

    u8.set(input.keysDown, base + INPUT_OFFSETS.keys_down);
    u8.set(input.keysPressed, base + INPUT_OFFSETS.keys_pressed);
    u8.set(input.keysRepeated, base + INPUT_OFFSETS.keys_repeated);

    u32[(base + INPUT_OFFSETS.modifiers) >> 2] = input.modifiers;

    const writeTextField = (str, offset, cap) => {
        const bytes = encoder.encode(str);
        const len = bytes.length < cap ? bytes.length : utf8Floor(bytes, cap - 1);
        u8.set(bytes.subarray(0, len), base + offset);
        u8.fill(0, base + offset + len, base + offset + cap);
    };
    writeTextField(input.textInput, INPUT_OFFSETS.text_input, INPUT_TEXT_BYTES);
    writeTextField(input.preedit, INPUT_OFFSETS.preedit, INPUT_PREEDIT_BYTES);
    i32[(base + INPUT_OFFSETS.preedit_cursor) >> 2]  = input.preeditCursor;
    i32[(base + INPUT_OFFSETS.preedit_sel_len) >> 2] = input.preeditSel;

    input.prevMouseDown = input.mouseDown;
    input.prevRightDown = input.rightDown;
    input.prevMiddleDown = input.middleDown;
    input.wheelDelta = 0;
    input.wheelDeltaX = 0;
    input.keysPressed.fill(0);
    input.keysRepeated.fill(0);
    input.textInput = "";
}

// The page the canvas lives in: "shared" when it shares the browser page with
// other content (an iframe on another page, HTML beside it), "whole" when it
// is the page. The canvas's data-wlx-page attribute decides; without it, a
// framed page is shared.
export function pageMode(attribute, framed) {
    if (attribute === "shared" || attribute === "whole") return attribute;
    return framed ? "shared" : "whole";
}

// The core's input claims (WLX_Input_Claims, pushed through set_input_claims)
// from their bits: what the next frame would use. A shared page keeps from
// the page what is claimed and leaves the rest.
export function decodeClaims(bits) {
    const claims = {};
    for (const [name, bit] of Object.entries(CLAIM_BITS)) claims[name] = (bits & bit) !== 0;
    return claims;
}

// Whether a DOM wheel event with these deltas would move something in Wollix,
// by the claims: true when any non-zero component's direction is claimed. A
// positive deltaY scrolls down and a positive deltaX right; up and left are
// toward offset 0.
export function wheelClaimed(claims, deltaX, deltaY) {
    if (deltaY < 0 && claims.wheelUp) return true;
    if (deltaY > 0 && claims.wheelDown) return true;
    if (deltaX < 0 && claims.wheelLeft) return true;
    if (deltaX > 0 && claims.wheelRight) return true;
    return false;
}

// The input record the page's events write and writeInputState copies into
// wasm memory each frame. Key presses and text do not go through it: they go
// to the module's key queue as they come (keysPressed and textInput stay
// empty).
export function createInputRecord({ commandIsSuper = false, keyboardAway = false } = {}) {
    return {
        mouseX: 0, mouseY: 0,
        mouseDown: false, prevMouseDown: false,
        rightDown: false, prevRightDown: false,
        middleDown: false, prevMiddleDown: false,
        wheelDelta: 0, wheelDeltaX: 0,
        keysDown: new Uint8Array(WLX_KEY_COUNT),
        keysPressed: new Uint8Array(WLX_KEY_COUNT),
        keysRepeated: new Uint8Array(WLX_KEY_COUNT),
        modifiers: 0,
        commandIsSuper,
        keyboardAway,
        textInput: "",
        // Composition state (WLX_Input_State.preedit*): the whole current
        // composition string, replaced on each update; empty = none. The
        // cursor and clause are -1 (unknown): the caret sits at the string's
        // end and no clause is marked.
        preedit: "",
        preeditCursor: -1,
        preeditSel: -1,
    };
}

// A key event's modifiers, as WLX_Key_Mod bits.
export function readModifiers(e) {
    let mods = 0;
    if (e.shiftKey) mods |= WLX_MOD.SHIFT;
    if (e.ctrlKey)  mods |= WLX_MOD.CTRL;
    if (e.altKey)   mods |= WLX_MOD.ALT;
    if (e.metaKey)  mods |= WLX_MOD.SUPER;
    return mods;
}

// The keyboard as the browser reports it, with no page in it: which keys are
// down and auto-repeating and which modifiers are held (the input record's
// keysDown, keysRepeated and modifiers), the presses and text it hands to the
// module's key queue, and which key events the browser does not get. The page
// supplies env:
//   input            the input record it writes into wasm memory
//   press(key, mods) a key press, with its own event's modifiers, to the queue
//   text(str)        text to the queue
//   keeps(e, key)    a shortcut the application keeps from the browser
//   proxyFocused()   the text proxy has the browser's focus
//   tabLeaves(e)     a shared page's Tab, left to the browser: true ends it
//   clipboard()      runs the frames of a copy or cut press inside its event
export function createKeyboard(env) {
    const input = env.input;
    // Once the page lost the browser's focus (another window, the address bar,
    // the find bar) with something held, its releases go elsewhere: a key
    // would count as down for good and its next press go unreported. It is
    // all let go, but only once a frame has read the press that may have
    // moved the focus, or Ctrl would be gone from its Ctrl+F.
    let letGo = false;
    function release() {
        letGo = false;
        input.keysDown.fill(0);
        input.modifiers = 0;
    }

    // First in every key event. macOS reports no release for a key let go
    // while Cmd is held, so that key too would count as down for good: all
    // keys are let go when Cmd comes up. One that is still held is down again
    // with its next repeat.
    function takeModifiers(e) {
        if (letGo) release();
        const mods = readModifiers(e);
        if (input.modifiers & ~mods & WLX_MOD.SUPER) input.keysDown.fill(0);
        input.modifiers = mods;
    }

    return {
        keydown(e) {
            takeModifiers(e);
            // A key the input method consumed (confirming, editing or
            // cancelling a composition) belongs to the composition, not to the
            // widget: the browser still dispatches its keydown. keyCode 229
            // also covers Safari, which ends the composition before the keydown.
            if (e.isComposing || e.keyCode === 229) return;
            if (env.tabLeaves(e)) return;
            const wlxKey = KEY_MAP[e.code];
            const proxyFocused = env.proxyFocused();
            if (wlxKey !== undefined) {
                const cmd = e.ctrlKey || e.metaKey;
                // Let the browser handle command-modifier shortcuts (copy, cut,
                // paste, select-all) so the native copy, cut and paste events
                // can carry the system clipboard, and leave F-keys to the
                // browser, except the shortcuts the application named; still
                // record the key for the widget. Other mapped keys keep their
                // default suppressed (arrows must not scroll the page), except
                // printable keys while the proxy has focus, which must reach it
                // so the browser turns them (and dead keys) into text.
                const printable = e.key.length === 1;
                if (env.keeps(e, wlxKey)
                        || (!cmd && !BROWSER_OWNED_KEYS.has(wlxKey) && !(proxyFocused && printable))) {
                    e.preventDefault();
                }
                // With Cmd held, a key that still counts as down may have been
                // let go unreported: its next press is one.
                if (e.repeat) {
                    input.keysRepeated[wlxKey] = 1;
                } else if (!input.keysDown[wlxKey] || e.metaKey) {
                    env.press(wlxKey, readModifiers(e));
                }
                input.keysDown[wlxKey] = 1;
                // Copy and cut: the widget copies the current selection before
                // the browser's native copy or cut event asks for it.
                if (cmd && (wlxKey === WLX_KEY.C || wlxKey === WLX_KEY.X)) env.clipboard();
            }
            // Text from printable keys, unless the proxy has focus, in which
            // case the browser delivers the text through it. Collected here,
            // the key is the application's alone, punctuation that KEY_MAP does
            // not name included: Firefox opens its quick find on / and ', and
            // that bar takes what is typed next.
            if (e.key.length === 1 && !e.ctrlKey && !e.metaKey && !proxyFocused) {
                e.preventDefault();
                env.text(e.key);
            }
        },
        keyup(e) {
            takeModifiers(e);
            const wlxKey = KEY_MAP[e.code];
            if (wlxKey !== undefined) input.keysDown[wlxKey] = 0;
        },
        // The page lost the browser's focus: whatever is held is let go once
        // a frame has read it.
        focusLost() {
            letGo = input.modifiers !== 0 || input.keysDown.includes(1);
        },
        // A frame's input was written. True when the keys were let go, so the
        // next frame must report them up.
        frameWritten() {
            if (!letGo) return false;
            release();
            return true;
        },
    };
}

// The touch-action of a shared page's canvas while touch pans the page.
const TOUCH_PANS = "pan-x pan-y pinch-zoom";

// A page Wollix shares with other content, with no page in it: whether its
// keyboard is away (the input record's keyboardAway), the Tab that comes in
// and the one left to the browser, and whether touch pans the page or presses
// Wollix. The page supplies env:
//   input              the input record it writes into wasm memory
//   setButton(b, down) a pointer button of the record
//   setTouchAction(v)  the canvas's touch-action
//   focusLost()        the keyboard lets go of what is held once a frame read it
//   wake()             the loop runs a frame
//
// The canvas starts with the page's panning and zoom, so a swipe that starts
// on it moves the page. A tap engages it: the canvas then takes every touch,
// as on a full page, until it loses the keyboard or a press lands elsewhere in
// its document. The browser reads the value when a gesture starts, so it
// changes between gestures. Until then a touch or pen press is held back: the
// browser decides whether it is a swipe only after the finger has moved, and
// the frames in between would press whatever is under it (a field taking the
// focus, a slider jumping to the finger). A press that ends on the canvas is a
// tap: it is delivered then, and its release with the next frame. A swipe the
// page took ends in pointercancel and delivers nothing.
//
// Tab: past the ring's first or last stop (the core does not claim that Tab)
// the browser moves the focus on. Coming in, the keydown went to whatever had
// the focus; the canvas gets the focus, then the keyup, which delivers one
// Tab, with Shift as the keyup has it.
export function createSharedPage(env) {
    const input = env.input;
    let touchEngaged = false;
    let heldPress = -1;         // the button of a press held back, -1 for none
    let tapRelease = -1;        // the button of a tap delivered, released after the next frame
    let tabEntry = false;       // the canvas got the focus; no key went down since
    let leavingByTab = false;   // a Tab was left to the browser at the ring's edge

    function engage(on) {
        touchEngaged = on;
        env.setTouchAction(on ? "none" : TOUCH_PANS);
    }
    engage(false);

    return {
        // A press on the canvas. One delivered brings the keyboard back at
        // once: the focus that follows from it may come frames later (Firefox
        // moves it into a frame asynchronously), and frames that ran the press
        // with the keyboard still away would let go of the field it focused.
        pointerDown(e) {
            if (e.pointerType !== "mouse" && !touchEngaged) {
                heldPress = e.button;
                return;
            }
            env.setButton(e.button, true);
            input.keyboardAway = false;
        },
        // A press that ends on the canvas. One held back was a tap: delivered
        // now, released after the next frame. A touch or a pen that ends here
        // was a tap or a drag the page left to Wollix, and engages the canvas;
        // one the page took as a swipe ends in pointercancel instead.
        pointerUp(e) {
            if (heldPress >= 0) {
                env.setButton(heldPress, true);
                tapRelease = heldPress;
                heldPress = -1;
                input.keyboardAway = false;
            } else {
                env.setButton(e.button, false);
            }
            if (e.pointerType !== "mouse" && !touchEngaged) engage(true);
        },
        // The browser took the pointer away: a press held back was the page's.
        pointerCancel() {
            heldPress = -1;
        },
        // A press landed elsewhere in the canvas's document.
        pressElsewhere() {
            if (touchEngaged) engage(false);
        },
        // The canvas got the browser's focus from outside (not from its proxy):
        // the keyboard is back, and the Tab that may have brought it is
        // delivered with its keyup.
        canvasFocused() {
            input.keyboardAway = false;
            leavingByTab = false;
            tabEntry = true;
        },
        // A key went down: the focus came by no Tab.
        keyDown() {
            tabEntry = false;
        },
        // A Tab's keyup: true when it delivers the Tab that brought the focus
        // in. Alt+Tab and Ctrl+Tab bring the window or the browser tab back;
        // their Tab is no move into the canvas.
        tabUp(e) {
            if (!tabEntry) return false;
            tabEntry = false;
            return !e.ctrlKey && !e.altKey && !e.metaKey;
        },
        // A Tab was left to the browser at the ring's edge.
        tabLeft() {
            leavingByTab = true;
        },
        // The focus is going because a Tab was left to the browser.
        leavingByTab() {
            return leavingByTab;
        },
        // The canvas and its proxy both lost the browser's focus: the keys are
        // let go, the keyboard is away and the core drops its own focus; touch
        // pans the page again until the next tap.
        keyboardLeft() {
            leavingByTab = false;
            tabEntry = false;
            if (touchEngaged) engage(false);
            if (input.keyboardAway) return;
            env.focusLost();
            input.keyboardAway = true;
            env.wake();
        },
        // A frame's input was written. True when a tap's release follows, for
        // the next frame to report it.
        frameWritten() {
            if (tapRelease < 0) return false;
            env.setButton(tapRelease, false);
            tapRelease = -1;
            return true;
        },
    };
}

// Whether the command key is Cmd, from navigator.platform: on a Mac, an iPhone
// and an iPad, which may call itself a Mac. A web build is compiled once for
// every system, so the core learns it from the page.
export function isApplePlatform(platform) {
    return /^(Mac|iPhone|iPad|iPod)/.test(platform || "");
}

// The keys whose shortcuts the application keeps from the browser (the
// keep_shortcut import). The browser wants its answer inside the key event, and
// the application reads the key a frame later, so it names them beforehand.
export function createShortcutList(commandIsSuper) {
    const kept = new Set();
    // The browser reaches the system clipboard only through its own copy, cut
    // and paste.
    const CLIPBOARD = new Set([WLX_KEY.C, WLX_KEY.X, WLX_KEY.V]);
    // The keys that type a character when pressed without the command key.
    const types = (key) => key === WLX_KEY.SPACE || (key >= WLX_KEY.A && key <= WLX_KEY[9]);
    return {
        // False: the key cannot be kept.
        add(key) {
            if (key <= WLX_KEY.NONE || key >= WLX_KEY_COUNT || CLIPBOARD.has(key)) return false;
            kept.add(key);
            return true;
        },
        // Whether the keydown event e for this key is a shortcut the application
        // keeps. The command key is the one wlx_mod_command_down reads: Cmd where
        // commandIsSuper, elsewhere Ctrl without Alt (the two are AltGr, which
        // types). The two change together.
        keeps(e, key) {
            const command = commandIsSuper ? e.metaKey : e.ctrlKey && !e.altKey;
            const alone = !e.ctrlKey && !e.altKey && !e.metaKey;
            return kept.has(key) && (command || (alone && !types(key)));
        },
    };
}

// The frame scheduler: when the next animation frame runs. During its frame
// an application may say when it needs the next one (the schedule_frame
// import): 0 now, a positive number of seconds later, negative only when
// input arrives; one that never says is given a frame on every tick. The
// page supplies env: now(), raf(cb), setTimeout(cb, ms), clearTimeout(id)
// and onFrame(timestamp), the frame body. Every decision of the resting
// loop is made here.
export function createScheduler(env) {
    const state = {
        scheduled: null,         // what this frame asked for; null = nothing
        lastScheduled: null,     // what the previous frame ended with
        framePending: false,     // an animation frame is already requested
        wakeTimer: 0,            // the timer of a positive request
        wakeDeadline: 0,         // frame-clock time that request comes due
        inputWake: false,        // the pending frame was asked for by an event
        inFrame: false,          // the module's frame export is running
        forceContinuous: false,  // ?wlx_continuous=1: ignore what is scheduled
        holdFrames: false,       // the first frame waits for start-up fonts
    };

    // Ask for one animation frame, unless one is already on its way.
    function requestFrame() {
        if (state.wakeTimer !== 0) {
            env.clearTimeout(state.wakeTimer);
            state.wakeTimer = 0;
        }
        if (state.framePending || state.holdFrames) return;
        state.framePending = true;
        env.raf(env.onFrame);
    }

    // Wake a resting loop: something the application reads has changed.
    function wake() {
        state.inputWake = true;
        requestFrame();
    }

    // Arm the one wake timer: a frame once `deadline` (frame-clock time) has
    // passed, `delayMs` from now. A timer already armed is replaced, never
    // left beside the new one: a second timer would fire after its frame
    // and keep the loop ticking instead of resting.
    function armWakeTimer(deadline, delayMs) {
        if (state.wakeTimer !== 0) env.clearTimeout(state.wakeTimer);
        state.wakeDeadline = deadline;
        const id = env.setTimeout(() => {
            if (state.wakeTimer !== id) return;
            state.wakeTimer = 0;
            requestFrame();
        }, Math.min(Math.max(delayMs, 0), 0x7fffffff));
        state.wakeTimer = id;
    }

    // After a frame (lastTime: its timestamp): act on what it scheduled.
    // Nothing scheduled (the application does not schedule its frames) or 0
    // runs the next tick; a positive delay runs one frame when it has
    // passed; a negative one rests until something wakes the loop.
    function scheduleNext(lastTime) {
        const s = state.forceContinuous ? null : state.scheduled;
        state.lastScheduled = s;
        if (s === null || s === 0 || Number.isNaN(s)) {
            requestFrame();
        } else if (s > 0) {
            armWakeTimer(lastTime + s * 1000, s * 1000);
        }
    }

    // A schedule made outside the frame export. It can only bring a frame
    // sooner: 0 wakes the loop now; a positive delay arms the timer when no
    // frame is already on its way and none is due earlier; a negative one
    // changes nothing.
    function scheduleBetweenFrames(s) {
        if (state.forceContinuous) return;
        if (s === 0 || Number.isNaN(s)) {
            wake();
        } else if (s > 0 && !state.framePending) {
            const now = env.now();
            const deadline = now + s * 1000;
            if (state.wakeTimer === 0 || deadline < state.wakeDeadline) armWakeTimer(deadline, s * 1000);
        }
    }

    // The schedule_frame import: read once the frame returns when made
    // inside it, acted on at once when made anywhere else.
    function schedule(s) {
        if (state.inFrame) state.scheduled = s;
        else scheduleBetweenFrames(s);
    }

    // A frame's entry: false when the frame must not run. A frame its timer
    // woke runs once the delay has passed on the frame clock, which is what
    // the application's timers are counted in. Animation ticks are whole
    // frames apart, so the first one after the timer can still be a
    // fraction of a millisecond short; the application would then find
    // nothing due and ask again.
    function admit(timestamp) {
        state.framePending = false;
        if (!state.inputWake && state.wakeDeadline > 0 && timestamp < state.wakeDeadline) {
            requestFrame();
            return false;
        }
        state.inputWake = false;
        state.wakeDeadline = 0;
        return true;
    }

    // Whether the previous frame ended on a wait the application scheduled:
    // the whole elapsed time is then real time, its timers set against it.
    function waited() {
        const l = state.lastScheduled;
        return l !== null && l !== 0 && !Number.isNaN(l);
    }

    return { state, requestFrame, wake, schedule, scheduleNext, admit, waited };
}

// ============================================================================
// Boot
// ============================================================================

async function main() {
    const canvas = document.getElementById(CANVAS_ID);
    if (!canvas) {
        console.error(`wollix_wasm.js: no <canvas id="${CANVAS_ID}"> found`);
        return;
    }
    const ctx = canvas.getContext("2d");

    // A resting loop runs again when something the application reads has
    // changed, so every listener that writes input state is registered
    // through listen(), which adds the event's wake beside it: a listener
    // cannot be added without one. The wake is one function, so a second
    // listener of the same type and target adds no second wake.
    function wakeOnEvent() { wake(); }
    function listen(target, type, handler, options) {
        if (handler !== null) target.addEventListener(type, handler, options);
        target.addEventListener(type, wakeOnEvent, { passive: true });
    }

    // A shared page: the canvas shares the browser page with other content,
    // in an iframe or beside other HTML (pageMode). It joins the page's Tab
    // order and takes keys only while it or its text proxy has the browser's
    // focus; Tab leaves it past the ring's first and last stops, as the core's
    // input claims say. The wheel is Wollix's only where the claims say
    // something would move, and touch pans the page until a tap. Otherwise
    // the canvas is the whole page and keeps every key, wheel and touch, as it
    // always has.
    const shared = pageMode(canvas.dataset.wlxPage, window.self !== window.top) === "shared";
    if (shared && !canvas.hasAttribute("tabindex")) canvas.tabIndex = 0;
    let claims = decodeClaims(0);   // nothing claimed until the core says

    // The text proxy: a hidden, focusable textarea the host focuses while an
    // editable text widget holds focus (set_text_input_area below). A canvas
    // never receives composition events and never engages the browser's
    // input method, so every character - plain, dead-key composed, IME
    // committed - is read from this element's events while it has focus, and
    // the keydown collector stands down. It is a funnel, never a store: its
    // value is cleared every frame outside a composition.
    const proxy = document.createElement("textarea");
    proxy.setAttribute("aria-hidden", "true");
    proxy.setAttribute("autocapitalize", "off");
    proxy.setAttribute("autocomplete", "off");
    proxy.setAttribute("autocorrect", "off");
    proxy.setAttribute("spellcheck", "false");
    proxy.setAttribute("tabindex", "-1");
    proxy.style.cssText = "position:fixed;left:0;top:0;width:1px;height:1px;opacity:0;" +
        "padding:0;border:0;margin:0;resize:none;overflow:hidden;pointer-events:none;" +
        "background:transparent;color:transparent;caret-color:transparent;z-index:-1";
    // In a shared page it sits right after the canvas, still out of the Tab
    // order.
    if (shared) canvas.after(proxy);
    else document.body.appendChild(proxy);
    let proxyActive = false;      // the core's anchor says an editable field has focus
    let proxyComposing = false;   // between compositionstart and compositionend
    let proxyDiscardEnd = false;  // the core ended this composition itself: its end text is not a commit

    // Shared state written by DOM events, read by writeInputToWasm(). A shared
    // page's canvas starts without the keyboard.
    const input = createInputRecord({
        commandIsSuper: isApplePlatform(navigator.platform),
        keyboardAway: shared,
    });

    // The proxy's composition and text events. compositionupdate carries the
    // whole current string (state, like SDL's editing event); compositionend
    // carries the committed text, which lands in the frame's text_input;
    // plain typing and Firefox's resolved dead keys arrive as insertText.
    // insertCompositionText is the browser mirroring the composition into
    // the proxy's own value and is ignored, so nothing is delivered twice.
    // The cursor and clause stay -1: compositionstart and compositionupdate
    // fire before the browser applies the update, so the proxy's selection
    // then still holds the previous string (the range about to be replaced),
    // not the input method's caret.
    function readProxyComposition(e) {
        input.preedit = e.data || "";
        input.preeditCursor = -1;
        input.preeditSel = -1;
    }
    listen(proxy, "compositionstart", (e) => {
        proxyComposing = true;
        proxyDiscardEnd = false;
        readProxyComposition(e);
    });
    listen(proxy, "compositionupdate", readProxyComposition);
    listen(proxy, "compositionend", (e) => {
        proxyComposing = false;
        input.preedit = "";
        input.preeditCursor = -1;
        input.preeditSel = -1;
        // A composition the core ended by taking focus off the field (the
        // inactive anchor) is already settled there: the field kept its
        // string, so the browser's end text must not land a second time.
        if (e.data && !proxyDiscardEnd) keyText(e.data);
        proxyDiscardEnd = false;
    });
    listen(proxy, "input", (e) => {
        if (e.isComposing || e.inputType !== "insertText") return;
        if (e.data) keyText(e.data);
    });
    listen(proxy, "beforeinput", (e) => {
        // The widget pastes through clipboard_get from the cache the paste
        // listener refreshed; the proxy must not swallow the text.
        if (e.inputType === "insertFromPaste") e.preventDefault();
    });
    listen(proxy, "blur", () => {
        // A composition interrupted by a focus change ends through
        // compositionend first (with its text); anything left is over.
        proxyComposing = false;
        input.preedit = "";
        input.preeditCursor = -1;
        input.preeditSel = -1;
    });
    listen(proxy, "focus", null);

    // Best-effort clipboard cache. The async Clipboard API cannot be read
    // synchronously mid-frame, so in-app copies populate this cache directly and
    // a DOM paste event refreshes it from the system clipboard when available.
    // It is what the application pastes, however old it is.
    let clipboardCache = "";
    // What the application copied in the frame a copy or cut key ran; null when
    // it copied nothing. Only this answers the browser's copy event: the cache
    // may hold an older text.
    let copiedByKey = null;
    let inClipboardFrame = false;

    let memory = null;    // WebAssembly.Memory, set after instantiation
    let keyExports = null;  // the module's key queue exports, set after instantiation
    let inputPtr = 0;     // pointer into wasm memory for WLX_Input_State
    let lastTime = 0;     // for get_frame_time
    let frameTime = 0;
    let targetInterval = TARGET_FPS > 0 ? 1000 / TARGET_FPS : 0;
    let lastRenderedTime = 0;

    // Frame scheduling (createScheduler): the page's clock and timers, and
    // onFrame as the frame body.
    const sched = createScheduler({
        now: () => performance.now(),
        raf: (cb) => requestAnimationFrame(cb),
        setTimeout: (cb, ms) => setTimeout(cb, ms),
        clearTimeout: (id) => clearTimeout(id),
        onFrame: (timestamp) => onFrame(timestamp),
    });
    const shortcuts = createShortcutList(input.commandIsSuper);
    const keyboard = createKeyboard({
        input,
        press: keyPress,
        text: keyText,
        keeps: (e, key) => shortcuts.keeps(e, key),
        proxyFocused: () => document.activeElement === proxy,
        tabLeaves: sharedTabLeaves,
        clipboard: pumpClipboardFrame,
    });
    const requestFrame = sched.requestFrame;
    const wake = sched.wake;
    let frameCount = 0;           // frames run, for ?wlx_frame_stats=1

    // Texture registry: maps handle -> { canvas, w, h, variants, bypassed }.
    // Handle 0 is reserved as invalid so the C side can short-circuit on a
    // zeroed WLX_Texture.
    const textures = new Map();
    let nextTextureHandle = 1;
    let liveScratchCanvas = null;
    let liveScratchCtx = null;
    let tintCachePixels = 0;
    let tintLruCounter = 0;
    let tintVariantGenerationCount = 0;
    let ctxFilterSupported = false;

    // Destination-sized scratch canvas used by the live-tint fallback when
    // ctx.filter is unavailable. The variant cache owns its own per-texture
    // canvases and does not consult this helper.
    function getLiveScratchContext(width, height) {
        if (!liveScratchCanvas) {
            liveScratchCanvas = createTextureCanvas(width, height);
            liveScratchCtx = liveScratchCanvas.getContext("2d");
        } else if (liveScratchCanvas.width !== width || liveScratchCanvas.height !== height) {
            liveScratchCanvas.width = width;
            liveScratchCanvas.height = height;
        }
        return liveScratchCtx;
    }

    // Drain LRU variants across all texture entries until the cache can fit
    // `neededPixels` within the budget. If a single new variant alone exceeds
    // the budget the loop runs the cache to empty and exits; the caller is
    // expected to fall back to a live-draw path in that case.
    function evictLruIfNeeded(neededPixels) {
        while (tintCachePixels + neededPixels > TINT_CACHE_PIXEL_BUDGET) {
            let lruEntry = null;
            let lruKey = -1;
            let lruTick = Infinity;
            for (const entry of textures.values()) {
                for (const [key, variant] of entry.variants) {
                    if (variant.lastUsed < lruTick) {
                        lruTick = variant.lastUsed;
                        lruEntry = entry;
                        lruKey = key;
                    }
                }
            }
            if (lruEntry === null) return;
            const variant = lruEntry.variants.get(lruKey);
            lruEntry.variants.delete(lruKey);
            tintCachePixels -= variant.pixels;
        }
    }

    function generateVariantFilter(entry, r, g, b) {
        try {
            const destCanvas = createTextureCanvas(entry.w, entry.h);
            const destCtx = destCanvas.getContext("2d");
            if (!destCtx) return null;

            const url = buildTintFilterUrl(r, g, b);
            destCtx.save();
            destCtx.filter = `url("${url}")`;
            destCtx.drawImage(entry.canvas, 0, 0);
            destCtx.restore();

            tintVariantGenerationCount++;
            return {
                canvas: destCanvas,
                lastUsed: ++tintLruCounter,
                pixels: entry.w * entry.h,
            };
        } catch (_e) {
            return null;
        }
    }

    function generateVariantScratch(entry, r, g, b) {
        const destCanvas = createTextureCanvas(entry.w, entry.h);
        const destCtx = destCanvas.getContext("2d");
        if (!destCtx) return null;

        destCtx.globalAlpha = 1;
        destCtx.globalCompositeOperation = "source-over";
        destCtx.drawImage(entry.canvas, 0, 0);
        destCtx.globalCompositeOperation = "multiply";
        destCtx.fillStyle = `rgb(${r},${g},${b})`;
        destCtx.fillRect(0, 0, entry.w, entry.h);
        destCtx.globalCompositeOperation = "destination-in";
        destCtx.drawImage(entry.canvas, 0, 0);
        destCtx.globalCompositeOperation = "source-over";

        tintVariantGenerationCount++;
        return {
            canvas: destCanvas,
            lastUsed: ++tintLruCounter,
            pixels: entry.w * entry.h,
        };
    }

    function ensureTintVariant(entry, r, g, b) {
        const key = packTintKey(r, g, b);
        const existing = entry.variants.get(key);
        if (existing) {
            existing.lastUsed = ++tintLruCounter;
            return existing;
        }
        const needed = entry.w * entry.h;
        evictLruIfNeeded(needed);
        // Drained but still can't fit (e.g. TINT_CACHE_PIXEL_BUDGET=0 rollback
        // config): signal the caller to take a live-draw path.
        if (tintCachePixels + needed > TINT_CACHE_PIXEL_BUDGET) {
            return null;
        }
        let variant = null;
        if (ctxFilterSupported) {
            variant = generateVariantFilter(entry, r, g, b);
        }
        if (!variant) {
            variant = generateVariantScratch(entry, r, g, b);
        }
        if (!variant) return null;
        entry.variants.set(key, variant);
        tintCachePixels += variant.pixels;
        return variant;
    }

    // Tint live every draw. Used by the large-texture bypass and by callers
    // whose variant could not be cached. Caller is responsible for managing
    // ctx.globalAlpha around the call.
    function drawTextureLive(entry, r, g, b, sx, sy, sw, sh, dx, dy, dw, dh) {
        if (ctxFilterSupported) {
            const url = buildTintFilterUrl(r, g, b);
            ctx.save();
            ctx.filter = `url("${url}")`;
            ctx.drawImage(entry.canvas, sx, sy, sw, sh, dx, dy, dw, dh);
            ctx.restore();
            fontStateLost();
            return;
        }
        const tw = Math.max(1, Math.ceil(Math.abs(dw)));
        const th = Math.max(1, Math.ceil(Math.abs(dh)));
        const tctx = getLiveScratchContext(tw, th);
        if (!tctx) {
            ctx.drawImage(entry.canvas, sx, sy, sw, sh, dx, dy, dw, dh);
            return;
        }
        tctx.clearRect(0, 0, tw, th);
        tctx.globalAlpha = 1;
        tctx.globalCompositeOperation = "source-over";
        tctx.drawImage(entry.canvas, sx, sy, sw, sh, 0, 0, tw, th);
        tctx.globalCompositeOperation = "multiply";
        tctx.fillStyle = `rgb(${r},${g},${b})`;
        tctx.fillRect(0, 0, tw, th);
        tctx.globalCompositeOperation = "destination-in";
        tctx.drawImage(entry.canvas, sx, sy, sw, sh, 0, 0, tw, th);
        tctx.globalCompositeOperation = "source-over";

        ctx.drawImage(liveScratchCanvas, 0, 0, tw, th, dx, dy, dw, dh);
    }

    // ========================================================================
    // Read a NUL-terminated C string from wasm memory
    // ========================================================================
    // The read stops at the end of memory, so a string the module left
    // unterminated cannot run the loop past it.
    function readCString(ptr) {
        const mem = new Uint8Array(memory.buffer);
        let end = ptr;
        while (end < mem.length && mem[end] !== 0) end++;
        return decoder.decode(mem.subarray(ptr, end));
    }

    // ========================================================================
    // Faces, the font state, and glyph widths
    // ========================================================================
    // Assigning ctx.font parses the string every time, even an unchanged
    // one, so the text imports go through setFont, which skips a repeat. A
    // restore and a canvas resize put back the canvas's own font, so both
    // call fontStateLost.
    let lastFont = null;
    function setFont(font) {
        if (font !== lastFont) {
            ctx.font = font;
            lastFont = font;
        }
    }
    function fontStateLost() {
        lastFont = null;
    }

    // Text spacing. Canvas letterSpacing adds a gap after every character,
    // the last one included; the core's spacing is the gap between
    // characters (Raylib's adapter: a measure adds n - 1 gaps for n
    // characters), so a spaced measure is one gap shorter than the canvas
    // says. Spaced text sets letterSpacing for its one call and puts 0 back,
    // so every other measure here (the width tables, classifyFace, the
    // batched advances, which the module asks for at spacing 0 only) runs
    // without it. A browser without letterSpacing ignores spacing in draw
    // and measure alike.
    const letterSpacingSupported = typeof CanvasRenderingContext2D !== "undefined"
        && "letterSpacing" in CanvasRenderingContext2D.prototype;
    function withSpacing(spacing, fn) {
        if (spacing === 0 || !letterSpacingSupported) return fn(0);
        ctx.letterSpacing = `${spacing}px`;
        try {
            return fn(spacing);
        } finally {
            ctx.letterSpacing = "0px";
        }
    }

    // A face: the CSS family list its text is drawn in, whether its glyph
    // widths add up (classifyFace), and its width tables by font size.
    // Handle 0 is the default face, the browser's sans-serif; a registered
    // face (font_load) draws in it too until it has loaded, and for good if
    // its load failed or it was removed.
    const defaultFace = { family: "sans-serif", additive: false, tables: new Map() };
    function faceFor(handle) {
        if (handle === 0) return defaultFace;
        const font = fonts.get(handle);
        return font !== undefined && font.face !== null ? font.face : defaultFace;
    }
    function fontString(face, fontSize) {
        return `${fontSize}px ${face.family}`;
    }

    // The sample classifyFace measures: common kerning pairs, digit pairs,
    // punctuation pairs, ligature-prone sequences, and pairs that put a
    // space beside a letter. All ASCII, one character per unit.
    const CLASSIFY_SAMPLE = [
        "AV", "AW", "AY", "AT", "Av", "Aw", "Ay", "FA", "LT", "LV", "LY", "PA",
        "TA", "Ta", "Te", "To", "Tr", "Tu", "Ty", "VA", "Va", "Ve", "Vo", "WA",
        "Wa", "We", "Wo", "YA", "Ya", "Ye", "Yo",
        "11", "17", "71", "77",
        "r.", "r,", "y.", "f.", "\"A", "'s",
        "ff", "fi", "fl", "ffi", "ffl", "->", "=>", "!=", "===", "<=", ">=", "//",
        "::", "www", "&&", "||",
        "A ", " A", "T ", " T",
    ];
    const CLASSIFY_SIZE = 64;          // px: a 0.02 em kern is 1.3 px here

    // A face is additive when, at CLASSIFY_SIZE, every sample measures the
    // same whole as the sum of its characters: it neither kerns nor forms
    // ligatures that change width, so a run's advances are the running sum
    // of its units' widths. A face is classified once, by the browser that
    // draws it, after it has loaded.
    function classifyFace(face) {
        setFont(fontString(face, CLASSIFY_SIZE));
        for (const s of CLASSIFY_SAMPLE) {
            let sum = 0;
            for (const ch of s) sum += ctx.measureText(ch).width;
            if (Math.abs(ctx.measureText(s).width - sum) > CLASSIFY_TOLERANCE) return false;
        }
        return true;
    }
    defaultFace.additive = classifyFace(defaultFace);

    // Glyph widths per face and size, measured once each: ASCII bytes in an
    // array, other units in a Map that is emptied when it fills. They serve
    // the additive answer, and the space width of the word-split one.
    const WIDTH_TABLES_PER_FACE = 64;
    const WIDTH_TABLE_UNITS_MAX = 4096;
    function widthTable(face, fontSize) {
        let table = face.tables.get(fontSize);
        if (table === undefined) {
            if (face.tables.size >= WIDTH_TABLES_PER_FACE) face.tables.clear();
            table = { ascii: new Float64Array(128).fill(NaN), other: new Map() };
            face.tables.set(fontSize, table);
        }
        return table;
    }
    // Both measure in the current font: set the table's own first.
    function asciiWidth(table, byte) {
        let w = table.ascii[byte];
        if (Number.isNaN(w)) {
            w = ctx.measureText(String.fromCharCode(byte)).width;
            table.ascii[byte] = w;
        }
        return w;
    }
    function unitWidth(table, unit) {
        let w = table.other.get(unit);
        if (w === undefined) {
            if (table.other.size >= WIDTH_TABLE_UNITS_MAX) table.other.clear();
            w = ctx.measureText(unit).width;
            table.other.set(unit, w);
        }
        return w;
    }


    // ========================================================================
    // Registered fonts (font_load, font_unload, font_generation)
    // ========================================================================
    // handle -> { path, face (null until loaded), fontFace }. Handles count
    // up from 1 and are never reused. fontGeneration counts every change of
    // a face's metrics, a load or a removal; the adapter polls it once a
    // frame and has the core measure text again when it moved.
    const fonts = new Map();
    let nextFontHandle = 1;
    let fontGeneration = 0;
    // Loads requested while the module initialises: the first frame waits
    // for them, at most FONT_STARTUP_WAIT_MS (see the end of start-up).
    const FONT_STARTUP_WAIT_MS = 3000;
    let collectingStartupFonts = false;
    const startupFonts = [];
    let loopStarted = false;      // the first frame has been asked for

    // Fetch one face, build it from its bytes, classify it, and let the
    // module know: a later load also wakes a resting loop. A failure is
    // reported once and leaves the handle in the default face.
    async function loadFont(handle, font) {
        try {
            const response = await fetch(font.path);
            if (!response.ok) throw new Error(`HTTP ${response.status}`);
            const bytes = await response.arrayBuffer();
            const fontFace = new FontFace(`wlx-font-${handle}`, bytes);
            await fontFace.load();
            if (fonts.get(handle) !== font) return;      // removed meanwhile
            document.fonts.add(fontFace);
            const face = { family: `"wlx-font-${handle}", sans-serif`, additive: false,
                           tables: new Map() };
            face.additive = classifyFace(face);
            font.fontFace = fontFace;
            font.face = face;
            fontGeneration++;
            if (loopStarted) wake();
        } catch (err) {
            if (fonts.get(handle) !== font) return;
            console.error(`[wollix] font load failed: ${font.path}: ${err && err.message ? err.message : err}`);
        }
    }

    // ========================================================================
    // Scissor state
    // ========================================================================
    // wollix restores parent clipping explicitly after ending a nested scissor.
    // Match that contract by keeping at most one active clip in Canvas at a time.
    let scissorActive = false;

    // ========================================================================
    // "wlx" module imports - the backend's callbacks: drawing, text
    // measure and fonts, textures, the one active clip (begin_scissor /
    // end_scissor), content scale, the frame clock and scheduling, the
    // clipboard, the cursor, URLs and the text-input (IME) anchor.
    // ========================================================================
    const wlxImports = {
        draw_rect(x, y, w, h, rgba) {
            ctx.fillStyle = cssColor(rgba);
            ctx.fillRect(x, y, w, h);
        },

        // Outlines lie inside the rect: each strokes the centre line of the
        // rect inset by half the stroke, so the stroke's outer edge is the
        // rect's, and a rounded one keeps the outer corner radius. That line
        // has no radius left under a stroke of twice the corner's, so a stroke
        // thicker than the corner is a filled frame: the rounded rect less the
        // square one inside. A stroke too thick for its rect fills it.
        draw_rect_lines(x, y, w, h, thick, rgba) {
            if (w - 2 * thick <= 0 || h - 2 * thick <= 0) {
                ctx.fillStyle = cssColor(rgba);
                ctx.fillRect(x, y, w, h);
                return;
            }
            ctx.strokeStyle = cssColor(rgba);
            ctx.lineWidth = thick;
            ctx.strokeRect(x + thick / 2, y + thick / 2, w - thick, h - thick);
        },

        draw_rect_rounded(x, y, w, h, roundness, _segments, rgba) {
            const r = Math.min(roundness * Math.min(w, h) / 2, Math.min(w, h) / 2);
            ctx.fillStyle = cssColor(rgba);
            ctx.beginPath();
            ctx.roundRect(x, y, w, h, r);
            ctx.fill();
        },

        draw_rect_rounded_lines(x, y, w, h, roundness, _segments, thick, rgba) {
            const r = Math.max(0, Math.min(roundness * Math.min(w, h) / 2, Math.min(w, h) / 2));
            if (w - 2 * thick <= 0 || h - 2 * thick <= 0) {
                ctx.fillStyle = cssColor(rgba);
                ctx.beginPath();
                ctx.roundRect(x, y, w, h, r);
                ctx.fill();
                return;
            }
            if (r > 0 && thick > r) {
                ctx.fillStyle = cssColor(rgba);
                ctx.beginPath();
                ctx.roundRect(x, y, w, h, r);
                ctx.rect(x + thick, y + thick, w - 2 * thick, h - 2 * thick);
                ctx.fill("evenodd");
                return;
            }
            ctx.strokeStyle = cssColor(rgba);
            ctx.lineWidth = thick;
            ctx.beginPath();
            ctx.roundRect(x + thick / 2, y + thick / 2, w - thick, h - thick, Math.max(0, r - thick / 2));
            ctx.stroke();
        },

        draw_circle(cx, cy, radius, _segments, rgba) {
            ctx.fillStyle = cssColor(rgba);
            ctx.beginPath();
            ctx.arc(cx, cy, radius, 0, Math.PI * 2);
            ctx.fill();
        },

        draw_ring(cx, cy, innerR, outerR, _segments, rgba) {
            const lineW = outerR - innerR;
            const midR = (innerR + outerR) / 2;
            ctx.strokeStyle = cssColor(rgba);
            ctx.lineWidth = lineW;
            ctx.beginPath();
            ctx.arc(cx, cy, midR, 0, Math.PI * 2);
            ctx.stroke();
        },

        draw_line(x1, y1, x2, y2, thick, rgba) {
            ctx.strokeStyle = cssColor(rgba);
            ctx.lineWidth = thick;
            ctx.beginPath();
            ctx.moveTo(x1, y1);
            ctx.lineTo(x2, y2);
            ctx.stroke();
        },

        draw_text_slice(textPtr, len, x, y, font, fontSize, spacing, rgba) {
            if (textPtr === 0 || len === 0) return;
            const mem = new Uint8Array(memory.buffer);
            const text = decoder.decode(mem.subarray(textPtr, textPtr + len));
            if (text.length === 0) return;
            ctx.fillStyle = cssColor(rgba);
            setFont(fontString(faceFor(font), fontSize));
            ctx.textBaseline = "top";
            withSpacing(spacing, () => ctx.fillText(text, x, y));
        },

        measure_text_slice(textPtr, len, font, fontSize, spacing, outWPtr, outHPtr) {
            const f32 = new Float32Array(memory.buffer);
            const wIdx = outWPtr >> 2;
            const hIdx = outHPtr >> 2;
            if (textPtr === 0 || len === 0) {
                f32[wIdx] = 0;
                f32[hIdx] = fontSize > 0 ? fontSize : 16;
                return;
            }
            const mem = new Uint8Array(memory.buffer);
            const text = decoder.decode(mem.subarray(textPtr, textPtr + len));
            setFont(fontString(faceFor(font), fontSize));
            f32[wIdx] = withSpacing(spacing, (gap) => ctx.measureText(text).width - gap);
            f32[hIdx] = fontSize > 0 ? fontSize : 16;
        },

        // Batched cumulative advances: one crossing fills the width of every
        // run prefix [0, unit_ends[i]), always all of them (a partial fill
        // would send the core to one crossing per unit). The answer depends
        // on the face's class (classifyFace):
        // - additive: the running sum of the units' widths, each measured
        //   once per face and size and kept (widthTable). classifyFace
        //   proves the sum for the face's own ASCII, so an all-ASCII run is
        //   answered by it. Any other unit can take its width from its
        //   neighbours: a glyph from a fallback face (the browser picks one
        //   per run, so CJK punctuation is wider beside CJK), a joining form,
        //   a conjunct, jamo. Such a run is measured whole once; when that
        //   agrees with the sum within CLASSIFY_TOLERANCE the sum stands,
        //   and otherwise every advance is the prefix so far measured whole,
        //   exact at a cost quadratic in the run. A run whose
        //   context-dependent widths cancel in its total keeps summed
        //   intermediate edges; none has been seen.
        // - otherwise, word split: inside a word, the word so far measured
        //   whole, so its kerning is the browser's own; at a space, the
        //   space's width added and the word restarted after it. A word that
        //   reaches WORD_UNITS_MAX units restarts as well, but only between
        //   two ASCII units, so a stretch of other units is always measured
        //   with its neighbours (the run's unit cap bounds the word). A kern
        //   across a space or an ASCII restart is not seen: one kerning pair
        //   at one edge, the size of error a whole-prefix measure also makes
        //   at its own end, where it cannot see the kern to the next unit.
        // An ASCII unit is never decoded; any other unit is decoded once.
        // Malformed bytes decode to U+FFFD per unit, while a whole-prefix
        // decode may merge a truncated sequence into one: a bounded,
        // garbage-input-only divergence. Returns the number of advances
        // filled.
        measure_text_advances(textPtr, len, font, fontSize, unitEndsPtr,
                              unitCount, outPtr) {
            if (textPtr === 0 || len === 0 || unitCount === 0) return 0;
            const ends = new Uint32Array(memory.buffer, unitEndsPtr, unitCount);
            const out = new Float32Array(memory.buffer, outPtr, unitCount);
            const face = faceFor(font);
            setFont(fontString(face, fontSize));
            const table = widthTable(face, fontSize);
            return fillAdvances(new Uint8Array(memory.buffer), textPtr, len, ends, unitCount, out, {
                additive: face.additive,
                asciiWidth: (b) => asciiWidth(table, b),
                unitWidth: (unit) => unitWidth(table, unit),
                measure: (str) => ctx.measureText(str).width,
            });
        },

        // Register the font file at the UTF-8 path (relative to the page)
        // and return its handle at once; the face loads in the background
        // (loadFont). 0 refuses an empty path.
        font_load(pathPtr, len) {
            if (pathPtr === 0 || len === 0) return 0;
            const path = decoder.decode(new Uint8Array(memory.buffer, pathPtr, len));
            const handle = nextFontHandle++;
            const font = { path, face: null, fontFace: null };
            fonts.set(handle, font);
            const loading = loadFont(handle, font);
            if (collectingStartupFonts) startupFonts.push(loading);
            return handle;
        },

        // Remove a face; its handle draws in the default face from now on.
        font_unload(handle) {
            const font = fonts.get(handle);
            if (font === undefined) return;
            fonts.delete(handle);
            if (font.fontFace !== null) document.fonts.delete(font.fontFace);
            fontGeneration++;
            if (loopStarted) wake();
        },

        font_generation() {
            return fontGeneration;
        },

        create_texture(rgbaPtr, width, height) {
            if (rgbaPtr === 0 || width <= 0 || height <= 0) return 0;
            const byteCount = width * height * 4;
            const bufLen = memory.buffer.byteLength;
            if (rgbaPtr < 0 || rgbaPtr + byteCount > bufLen) return 0;

            // slice() copies the bytes so the registry never references
            // memory.buffer (which detaches when WASM memory grows).
            const src = new Uint8Array(memory.buffer, rgbaPtr, byteCount);
            const pixels = new Uint8ClampedArray(byteCount);
            pixels.set(src);

            const imgData = new ImageData(pixels, width, height);
            const canvas = createTextureCanvas(width, height);
            const tctx = canvas.getContext("2d");
            if (!tctx) return 0;
            tctx.putImageData(imgData, 0, 0);

            const handle = nextTextureHandle++;
            textures.set(handle, {
                canvas,
                w: width,
                h: height,
                variants: new Map(),
                bypassed: width * height > TINT_LARGE_TEXTURE_PIXEL_THRESHOLD,
            });
            return handle;
        },

        destroy_texture(handle) {
            if (handle === 0) return;
            const entry = textures.get(handle);
            if (!entry) return;
            for (const variant of entry.variants.values()) {
                tintCachePixels -= variant.pixels;
            }
            textures.delete(handle);
        },

        // Non-white RGB tints are fully supported by this backend; do not
        // reintroduce a per-session warning here for non-white tints.
        draw_texture(handle, sx, sy, sw, sh, dx, dy, dw, dh, tint) {
            const entry = textures.get(handle);
            if (!entry) return;
            if (sw <= 0 || sh === 0 || dw === 0 || dh === 0) return;
            const { r, g, b, a } = unpackColor(tint);
            if (a === 0) return;

            const flip = sh < 0;   // the rows bottom up: mirrored about dst's middle
            if (flip) {
                sh = -sh;
                ctx.save();
                ctx.translate(0, 2 * dy + dh);
                ctx.scale(1, -1);
            }
            const prevAlpha = ctx.globalAlpha;
            ctx.globalAlpha = a / 255;

            if (r === 255 && g === 255 && b === 255) {
                ctx.drawImage(entry.canvas, sx, sy, sw, sh, dx, dy, dw, dh);
            } else if (entry.bypassed) {
                drawTextureLive(entry, r, g, b, sx, sy, sw, sh, dx, dy, dw, dh);
            } else {
                const variant = ensureTintVariant(entry, r, g, b);
                if (variant) {
                    ctx.drawImage(variant.canvas, sx, sy, sw, sh, dx, dy, dw, dh);
                } else {
                    drawTextureLive(entry, r, g, b, sx, sy, sw, sh, dx, dy, dw, dh);
                }
            }

            ctx.globalAlpha = prevAlpha;
            if (flip) {
                ctx.restore();
                fontStateLost();
            }
        },

        begin_scissor(x, y, w, h) {
            if (scissorActive) {
                ctx.restore();
                fontStateLost();
                scissorActive = false;
            }
            ctx.save();
            ctx.beginPath();
            ctx.rect(x, y, w, h);
            ctx.clip();
            scissorActive = true;
        },

        end_scissor() {
            if (scissorActive) {
                ctx.restore();
                fontStateLost();
                scissorActive = false;
            }
        },

        // Device pixels per CSS pixel; the canvas backing store is already
        // scaled by it in onFrame, so the core only snaps to its grid.
        content_scale() {
            return window.devicePixelRatio || 1;
        },

        get_frame_time() {
            return frameTime;
        },

        // Keep one key's shortcuts from the browser; 0 refuses the key.
        keep_shortcut(key) {
            if (shortcuts.add(key)) return 1;
            console.warn(`[wollix] wlx_wasm_keep_shortcut: key ${key} cannot be kept from the browser`);
            return 0;
        },

        // When the application needs its next frame, in seconds: 0 now,
        // positive that much later, negative only when input arrives. Made
        // inside the frame export it is read once the frame returns. Made
        // anywhere else (an export that delivered data, a callback) it acts
        // at once: the loop may be resting, and nothing else would end
        // that. An application that never calls it keeps the continuous
        // loop.
        schedule_frame(seconds) {
            sched.schedule(seconds);
        },

        // A monotonic clock in nanoseconds, for a module built with WLX_PERF
        // and WLX_WASM_PERF_TIMESTAMP: it times its own frames with it. The
        // value crosses as a 64-bit integer, so it is a BigInt here.
        perf_now_ns() {
            return BigInt(Math.round(performance.now() * 1e6));
        },

        // Open a URL from a NUL-terminated wasm-memory C string in a new tab.
        // The dashboard's reference links route through here on the WASM backend.
        open_url(strPtr) {
            if (strPtr === 0) return;
            const url = readCString(strPtr);
            try {
                window.open(url, "_blank", "noopener");
            } catch (e) {
                console.warn("open_url failed:", e);
            }
        },

        // Clipboard transport (best-effort). clipboard_get_into copies the cached
        // clipboard string into a wasm-side buffer and returns the byte count.
        clipboard_get_into(bufPtr, cap) {
            if (bufPtr === 0 || cap === 0) return 0;
            const mem = new Uint8Array(memory.buffer);
            const bytes = encoder.encode(clipboardCache);
            let n = Math.min(bytes.length, cap);
            // Do not split a UTF-8 codepoint at the cap boundary.
            while (n > 0 && (bytes[n] & 0xC0) === 0x80) n--;
            mem.set(bytes.subarray(0, n), bufPtr);
            return n;
        },

        // clipboard_set updates the cache and fires the async Clipboard API
        // write fire-and-forget (it cannot be awaited mid-frame). In the frame
        // of a copy or cut key the browser's copy event gets the text too.
        clipboard_set(textPtr, len) {
            if (textPtr === 0) { clipboardCache = ""; }
            else {
                const mem = new Uint8Array(memory.buffer);
                clipboardCache = decoder.decode(mem.subarray(textPtr, textPtr + len));
            }
            if (inClipboardFrame) copiedByKey = clipboardCache;
            if (navigator.clipboard && navigator.clipboard.writeText) {
                navigator.clipboard.writeText(clipboardCache).catch(() => {});
            }
        },

        // Cursor shape (WLX_Cursor_Shape: 0 arrow, 1 I-beam). The core calls
        // this only on change, so the style write is already rate-limited.
        // The enum is append-only and wollix_wasm.h static-asserts its size,
        // so a new shape fails the C build until this map learns it.
        set_cursor(shape) {
            canvas.style.cursor = (shape === 1) ? "text" : "default";
        },

        // Composition anchor (WLX_Text_Input_Area). The core calls this only
        // when the anchor changes: place the proxy at the caret (canvas
        // coordinates are CSS pixels inside the canvas rect) and focus it, or
        // blur it when no editable field has focus. The frame loop re-asserts
        // the focus while active.
        set_text_input_area(active, x, y, w, h, cursor, multiline, password) {
            proxyActive = active !== 0;
            if (!proxyActive) {
                if (proxyComposing) proxyDiscardEnd = true;
                // In a shared page the canvas keeps the keyboard: the focus
                // goes back to it, not to the page.
                if (document.activeElement === proxy) {
                    if (shared) focusCanvas();
                    else proxy.blur();
                }
                proxy.value = "";
                return;
            }
            const r = canvas.getBoundingClientRect();
            proxy.style.left = `${Math.round(r.left + x + cursor)}px`;
            proxy.style.top = `${Math.round(r.top + y)}px`;
            proxy.style.height = `${Math.max(1, Math.round(h))}px`;
            proxy.style.width = `${Math.max(1, Math.round(w - cursor))}px`;
            // A shared page's proxy takes the focus only from the canvas, never
            // from another control of the page.
            if (document.activeElement !== proxy && (!shared || document.activeElement === canvas)) {
                try { proxy.focus({ preventScroll: true }); } catch (_) { proxy.focus(); }
            }
        },

        // Input claims (WLX_Input_Claims, as bits). The core calls this only
        // when they change. A shared page reads them in its key handler.
        set_input_claims(bits) {
            claims = decodeClaims(bits);
        },
    };

    // ========================================================================
    // "env" module imports - bare-wasm specific
    // ========================================================================
    const envImports = {
        abort() {
            throw new Error("wasm abort");
        },

        puts(strPtr) {
            if (strPtr === 0) return 0;
            console.log(readCString(strPtr));
            return 0;
        },

    };

    // ========================================================================
    // Instantiate
    // ========================================================================
    const { instance } = await WebAssembly.instantiateStreaming(
        fetch(WASM_FILE),
        { wlx: wlxImports, env: envImports }
    );

    memory = instance.exports.memory;
    const wasmInit  = instance.exports.wlx_wasm_init;
    const wasmFrame = instance.exports.wlx_wasm_frame;
    // The module exports its WLX_Input_State as a global holding the
    // struct's address (the build's --export=wlx_wasm_input_state).
    const inputStateExport = instance.exports.wlx_wasm_input_state;
    if (!(inputStateExport instanceof WebAssembly.Global)) {
        throw new Error("wollix_wasm.js: missing input state export");
    }
    inputPtr = inputStateExport.value;
    keyExports = {
        press: instance.exports.wlx_wasm_key_press,
        textBuffer: instance.exports.wlx_wasm_key_text_buffer(),
        text: instance.exports.wlx_wasm_key_text,
        waiting: instance.exports.wlx_wasm_keys_waiting,
    };

    ctxFilterSupported = probeCtxFilterSupported();

    const queryParams = new URLSearchParams(window.location.search);

    // Frame scheduling switches for diagnosis. `?wlx_continuous=1` runs a
    // frame on every tick whatever the application scheduled, to tell a
    // frozen picture caused by a missed wake from one caused by anything
    // else. `?wlx_frame_stats=1` exposes how many frames have run and what
    // the last one scheduled.
    sched.state.forceContinuous = queryParams.get("wlx_continuous") === "1";
    if (queryParams.get("wlx_frame_stats") === "1") {
        window.__wlx_frame_stats__ = {
            get frames() { return frameCount; },
            get scheduled() { return sched.state.lastScheduled; },
        };
    }

    // Debug-only hooks. Enabled by appending `?wlx_debug=1` to the page URL.
    // wlx_debug_force_bypass(handle, on) flips the per-texture bypass flag so
    // a cached-path texture can be rendered via the live-tint path for
    // side-by-side inspection.
    if (queryParams.get("wlx_debug") === "1") {
        window.wlx_debug_force_bypass = (handle, on) => {
            const entry = textures.get(handle);
            if (!entry) return false;
            entry.bypassed = !!on;
            return true;
        };
        console.log(
            "[wollix] debug hooks: wlx_debug_force_bypass(handle, on); " +
            "ctxFilterSupported=" + ctxFilterSupported
        );
    }

    // Validation harness hooks. Enabled by `?wlx_tint_tests=1`. Exposes the
    // production import functions plus minimal read-only accessors so the
    // harness can drive scenarios without re-implementing imports. The harness
    // module is fetched only when the flag is set.
    if (queryParams.get("wlx_tint_tests") === "1") {
        window.__wlx_test_hooks__ = {
            TINT_CACHE_PIXEL_BUDGET,
            TINT_LARGE_TEXTURE_PIXEL_THRESHOLD,

            destroy_texture: wlxImports.destroy_texture,
            draw_texture: wlxImports.draw_texture,

            createTextureFromPixels(pixelBytes, w, h) {
                const imgData = new ImageData(
                    new Uint8ClampedArray(pixelBytes), w, h
                );
                const tcanvas = createTextureCanvas(w, h);
                const tctx = tcanvas.getContext("2d");
                if (!tctx) return 0;
                tctx.putImageData(imgData, 0, 0);
                const handle = nextTextureHandle++;
                textures.set(handle, {
                    canvas: tcanvas,
                    w, h,
                    variants: new Map(),
                    bypassed: w * h > TINT_LARGE_TEXTURE_PIXEL_THRESHOLD,
                });
                return handle;
            },

            getMainCtx() { return ctx; },

            getState() {
                return {
                    ctxFilterSupported,
                    tintCachePixels,
                    tintLruCounter,
                    tintVariantGenerationCount,
                    textureCount: textures.size,
                };
            },

            getTextureEntry(handle) {
                const e = textures.get(handle);
                if (!e) return null;
                const variants = [];
                for (const [key, v] of e.variants) {
                    variants.push({
                        key,
                        lastUsed: v.lastUsed,
                        pixels: v.pixels,
                    });
                }
                return {
                    w: e.w, h: e.h,
                    bypassed: e.bypassed,
                    variantCount: e.variants.size,
                    variants,
                };
            },

            getVariantImageData(handle, key) {
                const e = textures.get(handle);
                if (!e) return null;
                const v = e.variants.get(key);
                if (!v) return null;
                const vctx = v.canvas.getContext("2d");
                if (!vctx) return null;
                return vctx.getImageData(0, 0, e.w, e.h);
            },

            generateVariantFilterDirect(handle, r, g, b) {
                const e = textures.get(handle);
                if (!e) return null;
                return generateVariantFilter(e, r, g, b);
            },

            generateVariantScratchDirect(handle, r, g, b) {
                const e = textures.get(handle);
                if (!e) return null;
                return generateVariantScratch(e, r, g, b);
            },

            evictLruIfNeeded,
            packTintKey,

            clearAllVariants() {
                for (const e of textures.values()) {
                    for (const v of e.variants.values()) {
                        tintCachePixels -= v.pixels;
                    }
                    e.variants.clear();
                }
            },
            setCtxFilterSupported(value) {
                ctxFilterSupported = !!value;
            },
            resetVariantGenerationCount() {
                tintVariantGenerationCount = 0;
            },
            getProbedCtxFilterSupported() {
                return probeCtxFilterSupported();
            },
        };
        import("./wollix_wasm_tint_tests.js")
            .catch(err => console.error("[wollix] tint tests load failed:", err));
    }

    // Frames are held from before init: a frame init asks for
    // (schedule_frame) waits like any other, and runs when the hold ends.
    sched.state.holdFrames = true;
    collectingStartupFonts = true;
    wasmInit();
    collectingStartupFonts = false;
    sched.state.holdFrames = startupFonts.length > 0;

    // ========================================================================
    // Input event listeners
    // ========================================================================
    // Pointer events cover mouse, pen and touch with one listener set.
    // Capturing the pointer on press keeps move/up arriving while the pointer
    // is outside the canvas, so a drag released off-canvas ends cleanly
    // instead of leaving a button stuck down. touch-action: none stops the
    // browser from panning/zooming the page on touch drags.
    //
    // A shared page's touch, keyboard and Tab: createSharedPage.
    const sharedPage = shared ? createSharedPage({
        input,
        setButton: (button, down) => setPointerButton(button, down),
        setTouchAction: (value) => { canvas.style.touchAction = value; },
        focusLost: () => keyboard.focusLost(),
        wake: () => wake(),
    }) : null;
    if (!shared) canvas.style.touchAction = "none";

    function updatePointerPos(e) {
        const rect = canvas.getBoundingClientRect();
        input.mouseX = e.clientX - rect.left;
        input.mouseY = e.clientY - rect.top;
    }

    function setPointerButton(button, down) {
        if (button === 0)      input.mouseDown  = down;
        else if (button === 1) input.middleDown = down;
        else if (button === 2) input.rightDown  = down;
    }

    listen(canvas, "pointermove", updatePointerPos);

    // A press on a shared canvas brings the keyboard back at once: the focus
    // that follows from it may come frames later (Firefox moves it into a
    // frame asynchronously), and frames that ran the press with the keyboard
    // still away would let go of the field it focused.
    listen(canvas, "pointerdown", (e) => {
        updatePointerPos(e);
        if (sharedPage !== null) sharedPage.pointerDown(e);
        else setPointerButton(e.button, true);
        try { canvas.setPointerCapture(e.pointerId); } catch (_) { /* capture unsupported */ }
        // While a text field has focus the proxy must keep the browser's
        // focus through canvas clicks, or a click mid-composition would blur
        // it; the widget layer decides focus from the press itself. In a
        // shared page only while the proxy has it: otherwise the press's own
        // focus is what brings the keyboard back to the canvas.
        if (proxyActive && (!shared || document.activeElement === proxy)) e.preventDefault();
    });

    listen(canvas, "pointerup", (e) => {
        updatePointerPos(e);
        if (sharedPage !== null) sharedPage.pointerUp(e);
        else setPointerButton(e.button, false);
    });

    // The browser took the pointer away (touch became a scroll, the window
    // lost the device): release every button so nothing stays latched. A
    // press held back is dropped: the page took it.
    listen(canvas, "pointercancel", () => {
        if (sharedPage !== null) sharedPage.pointerCancel();
        input.mouseDown = false;
        input.rightDown = false;
        input.middleDown = false;
    });
    if (shared) {
        document.addEventListener("pointerdown", (e) => {
            if (e.target !== canvas) sharedPage.pressElsewhere();
        }, { capture: true });
    }

    // In a shared page the wheel is Wollix's only in a direction the core
    // claims, as something under the pointer would move; the rest, and
    // Ctrl+wheel (the page's zoom, a trackpad pinch), scroll and zoom the
    // page. The event's position moves the pointer, so the next claims are
    // for where the wheel is now that the page may have moved under it. An
    // event that cannot be cancelled belongs to a scroll the browser already
    // gave the page (a trackpad gesture that started where nothing was
    // claimed): taken as well, it would scroll both.
    listen(canvas, "wheel", (e) => {
        if (shared) {
            updatePointerPos(e);
            if (!e.cancelable || e.ctrlKey || !wheelClaimed(claims, e.deltaX, e.deltaY)) return;
        }
        e.preventDefault();
        let scale;
        if (e.deltaMode === 1)      scale = 1 / WHEEL_LINES_PER_DETENT;   // lines
        else if (e.deltaMode === 2) scale = 1;                            // pages
        else                        scale = 1 / WHEEL_PIXELS_PER_DETENT;  // pixels
        // DOM: positive deltaY scrolls the page down; the contract's positive
        // wheel is up. Horizontal keeps the same sign family (positive = back
        // toward offset 0).
        input.wheelDelta  += -e.deltaY * scale;
        input.wheelDeltaX += -e.deltaX * scale;
    }, { passive: false });

    canvas.addEventListener("contextmenu", (e) => e.preventDefault());

    // Render one synchronous frame outside the rAF cadence, from inside an
    // input event. Its schedule is not acted on: the event that called it
    // wakes the loop. False when no frame could run.
    function pumpFrame() {
        // No frame runs before the start-up hold ends, this one included:
        // it would draw and measure in a face still loading.
        if (sched.state.holdFrames) return false;
        const displayW = canvas.clientWidth;
        const displayH = canvas.clientHeight;
        const savedFrameTime = frameTime;
        frameTime = 0;              // extra paint: advance no animation time
        ctx.clearRect(0, 0, displayW, displayH);
        writeInputToWasm();
        sched.state.inFrame = true;
        try {
            wasmFrame(displayW, displayH);
        } finally {
            sched.state.inFrame = false;
            frameTime = savedFrameTime;
        }
        return true;
    }

    // The copy/cut path runs the frames of every press waiting, its own
    // included, so the widget copies the current selection into copiedByKey
    // (and fires the async clipboard write) while the browser is still inside
    // the user gesture, before the native copy or cut event asks for it.
    function pumpClipboardFrame() {
        inClipboardFrame = true;
        try {
            runWaitingKeys();
        } finally {
            inClipboardFrame = false;
        }
    }

    // Key presses and text go to the module's key queue (wlx_wasm_key_press,
    // wlx_wasm_key_text) as the browser delivers them, each press with the
    // modifiers of its own event; each frame takes its batch, so the presses
    // and the text keep the order they were made in. Before the module is
    // ready there is no queue, and nothing reaches it.
    function keyPress(wlxKey, mods) {
        if (keyExports !== null) keyExports.press(wlxKey, mods);
    }
    function keyText(str) {
        if (keyExports === null || !str) return;
        const buf = new Uint8Array(memory.buffer, keyExports.textBuffer, INPUT_TEXT_BYTES);
        keyExports.text(encoder.encodeInto(str, buf).written);
    }

    // Runs the frames of the presses and text waiting, inside the key event
    // that needs their result: the clipboard press, and a shared page's Tab,
    // which reads the claims. During the start-up hold no frame runs.
    function runWaitingKeys() {
        for (let i = 0; i < KEY_QUEUE_FRAMES && keyExports !== null && keyExports.waiting(); i++) {
            if (!pumpFrame()) break;
        }
    }

    function focusCanvas() {
        try { canvas.focus({ preventScroll: true }); } catch (_) { canvas.focus(); }
    }

    // A shared page's Tab past the ring's edge: the claims are the last
    // frame's, so the presses still waiting run first, and a Tab after
    // another inside one frame reads them after it. True: the browser moves
    // the focus on.
    function sharedTabLeaves(e) {
        if (!shared || e.key !== "Tab") return false;
        runWaitingKeys();
        if (e.ctrlKey || e.altKey || e.metaKey || (e.shiftKey ? claims.shiftTab : claims.tab)) return false;
        // The browser moves the focus on from the canvas: a move that started
        // at the proxy would land back on the canvas.
        sharedPage.tabLeft();
        if (document.activeElement === proxy) focusCanvas();
        return true;
    }

    function onKeyDown(e) {
        copiedByKey = null;
        if (sharedPage !== null) sharedPage.keyDown();
        keyboard.keydown(e);
    }

    function onKeyUp(e) {
        keyboard.keyup(e);
        if (sharedPage !== null && e.key === "Tab" && sharedPage.tabUp(e)) {
            keyPress(WLX_KEY.TAB, readModifiers(e));
        }
    }

    for (const target of shared ? [canvas, proxy] : [document]) {
        listen(target, "keydown", onKeyDown);
        listen(target, "keyup", onKeyUp);
    }

    // A shared page's keyboard comes and goes with the browser's focus: the
    // canvas getting it clears keyboard_away, the canvas and its proxy both
    // losing it lets go of the keys and sets keyboard_away, and the core drops
    // its own focus; touch then pans the page again until the next tap. A move
    // between the two is neither.
    function onSharedBlur(e) {
        const to = e.relatedTarget;
        if (to === canvas || to === proxy) return;
        if (to !== null || sharedPage.leavingByTab()) {
            sharedPage.keyboardLeft();
            return;
        }
        // Nothing in this document took the focus. A click on content that
        // takes none moves the document's focus off the canvas; so may the page
        // around a frame. Another window leaves it on the canvas, to come back
        // to, and is no loss, unless the page around the frame (of this origin,
        // so it can be asked) has the focus now.
        setTimeout(() => {
            const at = document.activeElement;
            if (at !== canvas && at !== proxy) {
                sharedPage.keyboardLeft();
                return;
            }
            if (document.hasFocus()) return;
            let aroundHasIt = false;
            try {
                aroundHasIt = window.top !== window.self && window.top.document.hasFocus();
            } catch (_) { /* another origin */ }
            if (aroundHasIt) sharedPage.keyboardLeft();
        }, 0);
    }
    if (shared) {
        listen(canvas, "focus", (e) => {
            if (e.relatedTarget === proxy) return;
            sharedPage.canvasFocused();
        });
        listen(canvas, "blur", onSharedBlur);
        listen(proxy, "blur", onSharedBlur);
        // The canvas may have the focus already, given before the host was
        // ready: a click while the module loaded, autofocus, the page's own
        // script. It has the keyboard then.
        if (document.activeElement === canvas) {
            input.keyboardAway = false;
            wake();
        }
    }

    // Best-effort cross-application paste: a real browser paste gesture refreshes
    // the cache from the system clipboard.
    listen(document, "paste", (e) => {
        if (e.clipboardData) clipboardCache = e.clipboardData.getData("text");
    });

    // Serve the browser's native copy/cut. The keydown above pumped a frame, so
    // copiedByKey already holds the widget's current selection; writing it here
    // happens synchronously inside the user gesture, so it reaches the system
    // clipboard even where the async Clipboard API is gated (e.g. Firefox) or
    // unavailable (non-secure context). This is the authoritative path;
    // clipboard_set's writeText remains a best-effort fallback.
    //
    // When the application copied nothing (no selection, a password, text of
    // the page beside the canvas) the event is the browser's: it copies what
    // the page has selected, or leaves the system clipboard as it is.
    function serveClipboardCopy(e) {
        if (copiedByKey === null || !e.clipboardData) return;
        e.clipboardData.setData("text/plain", copiedByKey);
        copiedByKey = null;
        e.preventDefault();
    }
    listen(document, "copy", serveClipboardCopy);
    listen(document, "cut", serveClipboardCopy);

    // ========================================================================
    // Write JS input state into wasm memory
    // ========================================================================
    function writeInputToWasm() {
        // Keep the proxy focused while a field has focus (a page click or a
        // tab switch can take it) and empty outside a composition, so its
        // value never accumulates and never interferes with the next one.
        // In a shared page only from the canvas: another control of the page
        // keeps the focus it took.
        if (proxyActive && document.activeElement !== proxy && document.hasFocus()
                && (!shared || document.activeElement === canvas)) {
            try { proxy.focus({ preventScroll: true }); } catch (_) { /* no focus */ }
        }
        if (!proxyComposing && proxy.value !== "") proxy.value = "";

        // The modifiers held: a frame that takes key presses from the queue
        // reads the ones they were made with instead.
        writeInputState(memory.buffer, inputPtr, input);
        if (sharedPage !== null && sharedPage.frameWritten()) wake();     // the next frame reports the tap's release
        if (keyboard.frameWritten()) wake();     // the next frame reports them up
    }

    // ========================================================================
    // Frame loop
    // ========================================================================
    function onFrame(timestamp) {
        if (!sched.admit(timestamp)) return;

        // Skip frame if below target interval
        if (targetInterval > 0) {
            if (lastRenderedTime > 0 && (timestamp - lastRenderedTime) < targetInterval - 1) {
                requestFrame();   // too soon: the next tick decides again
                return;
            }
            lastRenderedTime = timestamp;
        }

        // Compute frame time in seconds (elapsed between rendered frames).
        // After a wait the application scheduled, the whole wait is real
        // time: its timers were set against it. Any other gap (a background
        // tab, a stalled page) is clamped so animation does not jump.
        if (lastTime === 0) lastTime = timestamp;
        const elapsed = (timestamp - lastTime) / 1000;
        frameTime = sched.waited() ? elapsed : Math.min(elapsed, 0.25);
        lastTime = timestamp;

        // Resize canvas to match display size
        const dpr = window.devicePixelRatio || 1;
        const displayW = canvas.clientWidth;
        const displayH = canvas.clientHeight;
        // canvas.width is an integer; compare against the rounded target or
        // a fractional dpr reallocates the backing store every frame.
        const targetW = Math.round(displayW * dpr);
        const targetH = Math.round(displayH * dpr);
        if (canvas.width !== targetW || canvas.height !== targetH) {
            canvas.width = targetW;
            canvas.height = targetH;
            fontStateLost();
        }
        // The transform follows the ratio on every frame, not only on a
        // resize: a browser zoom can change the ratio and the CSS size
        // together and leave the backing size as it was.
        ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

        // Clear
        ctx.clearRect(0, 0, displayW, displayH);

        // Push input into wasm memory
        writeInputToWasm();

        // Call the wasm frame function with canvas dimensions. A frame that
        // throws still schedules the next, as the loop did when it asked
        // for the next tick first: the error reaches the console, and the
        // loop goes on.
        sched.state.scheduled = null;
        sched.state.inFrame = true;
        try {
            wasmFrame(displayW, displayH);
            frameCount++;
            // Presses and text still waiting take frames of their own in this
            // tick, as they would have inside their key events: no animation
            // time passes in them, the tick shows the last, and the last one's
            // schedule is the one acted on.
            for (let i = 0; i < KEY_QUEUE_FRAMES && keyExports !== null && keyExports.waiting(); i++) {
                frameTime = 0;
                ctx.clearRect(0, 0, displayW, displayH);
                writeInputToWasm();
                sched.state.scheduled = null;
                wasmFrame(displayW, displayH);
                frameCount++;
            }
        } finally {
            sched.state.inFrame = false;
            sched.scheduleNext(lastTime);
        }
    }

    // ========================================================================
    // Wake paths
    // ========================================================================
    // The input listeners carry their wakes (listen()). The proxy's focus
    // writes nothing but changes what a frame does with it. The window: a focus change (the proxy is re-focused from the frame),
    // a page shown again, a canvas that changed size, a display with another
    // pixel ratio. The running loop used to notice the last two by looking
    // every frame.
    window.addEventListener("focus", () => {
        // A framed shared page whose frame got the focus with nothing focused
        // inside (the page around focused the frame) hands it to the canvas.
        if (shared && window.self !== window.top && document.activeElement === document.body) {
            focusCanvas();
        }
        wake();
    });
    window.addEventListener("blur", () => {
        keyboard.focusLost();
        wake();
    });
    window.addEventListener("pageshow", wake);
    window.addEventListener("resize", wake);
    document.addEventListener("visibilitychange", () => {
        if (!document.hidden) wake();
    });
    if (typeof ResizeObserver === "function") {
        new ResizeObserver(wake).observe(canvas);
    }
    function watchPixelRatio() {
        if (typeof window.matchMedia !== "function") return;
        const query = window.matchMedia(`(resolution: ${window.devicePixelRatio || 1}dppx)`);
        query.addEventListener("change", () => {
            wake();
            watchPixelRatio();    // the query names the old ratio: watch the new one
        }, { once: true });
    }
    watchPixelRatio();

    // The events above are how a size or pixel-ratio change normally
    // arrives, but not every browser reports every such change, and the
    // loop that used to compare both on each frame may now be at rest. So
    // they are compared here twice a second, without drawing anything; a
    // difference wakes the loop, which resizes the canvas as it always did.
    let seenRatio = window.devicePixelRatio || 1;
    let seenWidth = canvas.clientWidth;
    let seenHeight = canvas.clientHeight;
    setInterval(() => {
        const ratio = window.devicePixelRatio || 1;
        if (ratio === seenRatio && canvas.clientWidth === seenWidth
                && canvas.clientHeight === seenHeight) return;
        seenRatio = ratio;
        seenWidth = canvas.clientWidth;
        seenHeight = canvas.clientHeight;
        wake();
    }, 500);

    // A face requested while the module initialised is drawn from the first
    // frame: until those loads have settled, at most FONT_STARTUP_WAIT_MS,
    // requestFrame asks for nothing (the listeners above still collect
    // input). A face still loading then swaps in when it arrives.
    if (sched.state.holdFrames) {
        await Promise.race([
            Promise.allSettled(startupFonts),
            new Promise((resolve) => setTimeout(resolve, FONT_STARTUP_WAIT_MS)),
        ]);
        sched.state.holdFrames = false;
    }
    loopStarted = true;
    wake();
}

// A page runs the host; node imports the testable pieces above without it.
if (typeof document !== "undefined") main();
