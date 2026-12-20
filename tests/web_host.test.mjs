// web_host.test.mjs - the web host's decisions under node --test, without
// a browser: the frame scheduler on a fake clock and fake timers, the command
// key on platform names, the list of kept shortcuts on plain event records, the
// input writer on a plain ArrayBuffer, the advances algorithm on stub
// measures, and a shared page's mode and input claims. Run by `make test`.

import { test } from "node:test";
import assert from "node:assert/strict";
import {
    createScheduler, createShortcutList, isApplePlatform, writeInputState, fillAdvances, INPUT_OFFSETS,
    pageMode, decodeClaims, wheelClaimed, createKeyBatch,
} from "../web/wollix_wasm.js";

// ----------------------------------------------------------------------------
// The scheduler
// ----------------------------------------------------------------------------

// A page stand-in: animation frames and timers queue here until a test runs
// them; the clock is set by hand.
function fakePage() {
    const page = { t: 0, rafs: [], timers: new Map(), nextId: 1 };
    page.env = {
        now: () => page.t,
        raf: (cb) => { page.rafs.push(cb); },
        setTimeout: (cb, ms) => { const id = page.nextId++; page.timers.set(id, { cb, ms }); return id; },
        clearTimeout: (id) => { page.timers.delete(id); },
        onFrame: () => {},
    };
    return page;
}

// Runs the requested animation frame at ts as the host's onFrame does: the
// entry gate, then a frame whose application asks for `asks` (undefined:
// asks nothing), then scheduleNext. Returns whether the frame ran.
function runFrame(page, sched, ts, asks) {
    assert.equal(page.rafs.length, 1, "one animation frame requested");
    page.rafs.shift();
    page.t = ts;
    if (!sched.admit(ts)) return false;
    sched.state.scheduled = null;
    sched.state.inFrame = true;
    if (asks !== undefined) sched.schedule(asks);
    sched.state.inFrame = false;
    sched.scheduleNext(ts);
    return true;
}

function fireOnlyTimer(page) {
    assert.equal(page.timers.size, 1, "one wake timer armed");
    const [id, t] = [...page.timers][0];
    page.timers.delete(id);
    t.cb();
    return t.ms;
}

test("a frame that asks for nothing negative rests: no frame, no timer", () => {
    const page = fakePage();
    const sched = createScheduler(page.env);
    sched.wake();
    assert.ok(runFrame(page, sched, 16, -1));
    assert.equal(page.rafs.length, 0);
    assert.equal(page.timers.size, 0);
    // Input wakes it.
    sched.wake();
    assert.equal(page.rafs.length, 1);
});

test("zero, NaN or no schedule run the next tick", () => {
    for (const asks of [0, NaN, undefined]) {
        const page = fakePage();
        const sched = createScheduler(page.env);
        sched.wake();
        assert.ok(runFrame(page, sched, 16, asks));
        assert.equal(page.rafs.length, 1, `asks ${asks}`);
        assert.equal(page.timers.size, 0, `asks ${asks}`);
    }
});

test("a positive schedule arms one timer and runs at its deadline", () => {
    const page = fakePage();
    const sched = createScheduler(page.env);
    sched.wake();
    assert.ok(runFrame(page, sched, 1000, 0.5));
    assert.equal(page.rafs.length, 0);
    assert.equal(fireOnlyTimer(page), 500);
    // The tick after the timer can be a fraction short: it waits.
    assert.equal(runFrame(page, sched, 1499.9, undefined), false);
    assert.ok(runFrame(page, sched, 1500, -1));
    assert.ok(sched.waited(), "the wait was the application's");
});

test("an input wake runs the frame before a pending deadline", () => {
    const page = fakePage();
    const sched = createScheduler(page.env);
    sched.wake();
    assert.ok(runFrame(page, sched, 1000, 2));
    sched.wake();
    assert.equal(page.timers.size, 0, "the request replaces the timer");
    assert.ok(runFrame(page, sched, 1100, -1));
});

test("a second wake while a frame is pending requests nothing more", () => {
    const page = fakePage();
    const sched = createScheduler(page.env);
    sched.wake();
    sched.wake();
    sched.requestFrame();
    assert.equal(page.rafs.length, 1);
});

test("a schedule between frames only brings a frame sooner", () => {
    const page = fakePage();
    const sched = createScheduler(page.env);
    sched.wake();
    assert.ok(runFrame(page, sched, 0, -1));
    page.t = 100;
    sched.schedule(-1);                      // negative: nothing
    assert.equal(page.rafs.length + page.timers.size, 0);
    sched.schedule(1);                       // arms a timer due at 1100
    assert.equal(page.timers.size, 1);
    sched.schedule(2);                       // later: kept as it was
    assert.equal([...page.timers.values()][0].ms, 1000);
    sched.schedule(0.5);                     // sooner: replaces it
    assert.equal(page.timers.size, 1);
    assert.equal([...page.timers.values()][0].ms, 500);
    sched.schedule(0);                       // now
    assert.equal(page.rafs.length, 1);
    assert.equal(page.timers.size, 0);
});

test("continuous mode ignores the schedule; a hold requests no frame", () => {
    const page = fakePage();
    const sched = createScheduler(page.env);
    sched.state.forceContinuous = true;
    sched.wake();
    assert.ok(runFrame(page, sched, 16, -1));
    assert.equal(page.rafs.length, 1);

    const held = fakePage();
    const s2 = createScheduler(held.env);
    s2.state.holdFrames = true;
    s2.wake();
    assert.equal(held.rafs.length, 0);
    s2.state.holdFrames = false;
    s2.wake();
    assert.equal(held.rafs.length, 1);
});

// ----------------------------------------------------------------------------
// The input writer
// ----------------------------------------------------------------------------

function freshInput() {
    return {
        mouseX: 0, mouseY: 0,
        mouseDown: false, prevMouseDown: false,
        rightDown: false, prevRightDown: false,
        middleDown: false, prevMiddleDown: false,
        wheelDelta: 0, wheelDeltaX: 0,
        keysDown: new Uint8Array(64), keysPressed: new Uint8Array(64),
        keysRepeated: new Uint8Array(64),
        modifiers: 0,
        textInput: "", preedit: "", preeditCursor: -1, preeditSel: -1,
        keyboardAway: false,
    };
}

test("a click is the frame a button went down; the next frame holds it", () => {
    const buf = new ArrayBuffer(2048);
    const u8 = new Uint8Array(buf);
    const base = 64;
    const input = freshInput();
    input.mouseDown = true;
    input.rightDown = true;
    writeInputState(buf, base, input);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_down], 1);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_clicked], 1);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_right_clicked], 1);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_middle_clicked], 0);
    writeInputState(buf, base, input);       // still held
    assert.equal(u8[base + INPUT_OFFSETS.mouse_down], 1);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_clicked], 0);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_right_clicked], 0);
    input.middleDown = true;
    writeInputState(buf, base, input);
    assert.equal(u8[base + INPUT_OFFSETS.mouse_middle_clicked], 1);
});

test("the input record lands at its offsets and the per-frame fields reset", () => {
    const buf = new ArrayBuffer(2048);
    const base = 128;
    const i32 = new Int32Array(buf), u8 = new Uint8Array(buf);
    const f32 = new Float32Array(buf), u32 = new Uint32Array(buf);
    const input = freshInput();
    input.mouseX = -7; input.mouseY = 300;
    input.wheelDelta = 1.5; input.wheelDeltaX = -2;
    input.keysDown[3] = 1; input.keysPressed[3] = 1; input.keysRepeated[4] = 1;
    input.modifiers = 5;
    input.textInput = "abé";
    input.preedit = "x"; input.preeditCursor = 1; input.preeditSel = 0;
    writeInputState(buf, base, input);
    assert.equal(u8[base + INPUT_OFFSETS.command_is_super], 0);
    assert.equal(i32[(base + INPUT_OFFSETS.mouse_x) >> 2], -7);
    assert.equal(i32[(base + INPUT_OFFSETS.mouse_y) >> 2], 300);
    assert.equal(f32[(base + INPUT_OFFSETS.wheel_delta) >> 2], 1.5);
    assert.equal(f32[(base + INPUT_OFFSETS.wheel_delta_x) >> 2], -2);
    assert.equal(u8[base + INPUT_OFFSETS.keys_down + 3], 1);
    assert.equal(u8[base + INPUT_OFFSETS.keys_pressed + 3], 1);
    assert.equal(u8[base + INPUT_OFFSETS.keys_repeated + 4], 1);
    assert.equal(u32[(base + INPUT_OFFSETS.modifiers) >> 2], 5);
    const t = base + INPUT_OFFSETS.text_input;
    assert.deepEqual([...u8.subarray(t, t + 5)], [0x61, 0x62, 0xC3, 0xA9, 0]);
    assert.equal(i32[(base + INPUT_OFFSETS.preedit_cursor) >> 2], 1);
    // Reset for the next frame.
    assert.equal(input.wheelDelta, 0);
    assert.equal(input.keysPressed[3], 0);
    assert.equal(input.keysRepeated[4], 0);
    assert.equal(input.textInput, "");
    assert.equal(input.keysDown[3], 1, "a held key stays down");
    // The command key is no event: it stays as the page found it.
    input.commandIsSuper = true;
    for (let frame = 0; frame < 2; frame++) {
        u8[base + INPUT_OFFSETS.command_is_super] = 0;
        writeInputState(buf, base, input);
        assert.equal(u8[base + INPUT_OFFSETS.command_is_super], 1);
    }
    assert.equal(u8[base + INPUT_OFFSETS.mouse_middle_clicked], 0, "its neighbours are untouched");
    assert.equal(f32[(base + INPUT_OFFSETS.wheel_delta) >> 2], 0);
});

test("the keyboard being away is held state, in the byte after the command key", () => {
    const buf = new ArrayBuffer(2048);
    const base = 32;
    const u8 = new Uint8Array(buf);
    const f32 = new Float32Array(buf);
    const input = freshInput();
    writeInputState(buf, base, input);
    assert.equal(u8[base + INPUT_OFFSETS.keyboard_away], 0, "a page that never says has the keyboard");
    input.keyboardAway = true;
    input.wheelDelta = 0.5;
    for (let frame = 0; frame < 2; frame++) {
        writeInputState(buf, base, input);
        assert.equal(u8[base + INPUT_OFFSETS.keyboard_away], 1);
    }
    assert.equal(INPUT_OFFSETS.keyboard_away, INPUT_OFFSETS.command_is_super + 1);
    assert.equal(u8[base + INPUT_OFFSETS.command_is_super], 0, "its neighbours are untouched");
    assert.equal(f32[(base + INPUT_OFFSETS.wheel_delta) >> 2], 0);
    input.keyboardAway = false;
    writeInputState(buf, base, input);
    assert.equal(u8[base + INPUT_OFFSETS.keyboard_away], 0);
});

test("committed text past its field is cut at a sequence boundary and terminated", () => {
    const buf = new ArrayBuffer(2048);
    const base = 0;
    const u8 = new Uint8Array(buf);
    u8.fill(0xAA);
    const input = freshInput();
    input.textInput = "é".repeat(200);  // 400 bytes into 128
    writeInputState(buf, base, input);
    const t = base + INPUT_OFFSETS.text_input;
    const field = u8.subarray(t, t + 128);
    const end = field.indexOf(0);
    assert.equal(end, 126, "63 whole two-byte sequences");
    assert.ok(field.subarray(end).every((b) => b === 0), "the rest is zeroed");
});

// ----------------------------------------------------------------------------
// The shortcuts kept from the browser
// ----------------------------------------------------------------------------

// Key codes of wollix.h (tools/web_check.py holds the host's table to them).
const KEY = { NONE: 0, ENTER: 2, SPACE: 5, A: 10, C: 12, F: 15, G: 16, V: 31, X: 33, Z: 35,
              0: 36, 9: 45, DELETE: 46, F3: 53, F5: 55, INSERT: 63, COUNT: 64 };

// The modifiers of a keydown event, held ones named: "ctrl shift".
function held(names) {
    const on = names.split(" ");
    return { ctrlKey: on.includes("ctrl"), shiftKey: on.includes("shift"),
             altKey: on.includes("alt"), metaKey: on.includes("meta") };
}

function keptWith(list, key) {
    return ["", "shift", "ctrl", "ctrl shift", "alt", "ctrl alt", "ctrl alt shift", "meta",
            "meta shift", "alt meta", "ctrl meta"].filter((m) => list.keeps(held(m), key));
}

// The same list where the command key is Ctrl and where it is Cmd.
const ON_CTRL = ["ctrl", "ctrl shift", "ctrl meta"];
const ON_CMD  = ["meta", "meta shift", "alt meta", "ctrl meta"];

test("the command key is Cmd on a Mac, an iPad and an iPhone", () => {
    for (const name of ["MacIntel", "MacPPC", "Macintosh", "iPhone", "iPad", "iPod", "iPod touch"]) {
        assert.equal(isApplePlatform(name), true, name);
    }
    for (const name of ["Win32", "Windows", "Linux x86_64", "Linux armv81", "Android", "FreeBSD amd64",
                        "CrOS", "", undefined, "not a Mac"]) {
        assert.equal(isApplePlatform(name), false, String(name));
    }
});

test("a key that types is kept with the command key, with and without Shift", () => {
    for (const commandIsSuper of [false, true]) {
        const list = createShortcutList(commandIsSuper);
        for (const key of [KEY.A, KEY.F, KEY.Z, KEY[0], KEY[9], KEY.SPACE]) {
            assert.ok(list.add(key));
            // Never alone or with AltGr: the key types a character then.
            assert.deepEqual(keptWith(list, key), commandIsSuper ? ON_CMD : ON_CTRL, `key ${key}`);
        }
    }
});

test("any other key is kept alone as well", () => {
    for (const commandIsSuper of [false, true]) {
        const list = createShortcutList(commandIsSuper);
        for (const key of [KEY.F3, KEY.F5, KEY.ENTER, KEY.DELETE, KEY.INSERT]) {
            assert.ok(list.add(key));
            assert.deepEqual(keptWith(list, key), ["", "shift", ...(commandIsSuper ? ON_CMD : ON_CTRL)],
                             `key ${key}`);
        }
    }
});

test("a key that was not named is the browser's", () => {
    const list = createShortcutList(false);
    assert.deepEqual(keptWith(list, KEY.F3), [], "an empty list keeps nothing");
    list.add(KEY.F);
    list.add(KEY.F);
    for (const key of [KEY.G, KEY.A, KEY.F3, KEY.NONE]) assert.deepEqual(keptWith(list, key), [], `key ${key}`);
});

test("the clipboard's keys and values that are no key are refused", () => {
    const list = createShortcutList(true);
    for (const key of [KEY.C, KEY.X, KEY.V, KEY.NONE, -1, KEY.COUNT, 1000]) {
        assert.equal(list.add(key), false, `key ${key}`);
        assert.deepEqual(keptWith(list, key), [], `key ${key}`);
    }
});

// ----------------------------------------------------------------------------
// The advances algorithm
// ----------------------------------------------------------------------------

function unitEnds(str) {
    const bytes = new TextEncoder().encode(str);
    const ends = [];
    let i = 0;
    for (const ch of str) {
        i += new TextEncoder().encode(ch).length;
        ends.push(i);
    }
    return { bytes, ends: Uint32Array.from(ends) };
}

test("an additive face sums its per-unit widths", () => {
    const { bytes, ends } = unitEnds("abéc");
    const out = new Float32Array(ends.length);
    const n = fillAdvances(bytes, 0, bytes.length, ends, ends.length, out, {
        additive: true,
        asciiWidth: () => 10,
        unitWidth: () => 12,
        measure: (s) => [...s].reduce((w, ch) => w + (ch.charCodeAt(0) < 0x80 ? 10 : 12), 0),
    });
    assert.equal(n, 4);
    assert.deepEqual([...out], [10, 20, 32, 42]);
});

test("an additive face whose run disagrees with its sum falls back to prefixes", () => {
    const { bytes, ends } = unitEnds("aéb");
    const out = new Float32Array(ends.length);
    fillAdvances(bytes, 0, bytes.length, ends, ends.length, out, {
        additive: true,
        asciiWidth: () => 10,
        unitWidth: () => 10,
        measure: (s) => [...s].length * 10 + 3,   // a kern the sum misses
    });
    assert.deepEqual([...out], [13, 23, 33]);
});

test("word split measures inside a word whole and adds spaces", () => {
    const { bytes, ends } = unitEnds("ab cd");
    const out = new Float32Array(ends.length);
    fillAdvances(bytes, 0, bytes.length, ends, ends.length, out, {
        additive: false,
        asciiWidth: (b) => (b === 0x20 ? 4 : 10),
        unitWidth: () => 10,
        measure: (s) => s.length * 10 - (s.length > 1 ? 1 : 0),   // kerned pairs
    });
    assert.deepEqual([...out], [10, 19, 23, 33, 42]);
});

// ----------------------------------------------------------------------------
// A shared page
// ----------------------------------------------------------------------------

test("the page attribute decides the mode, and a frame is shared without it", () => {
    assert.equal(pageMode("shared", false), "shared");
    assert.equal(pageMode("shared", true), "shared");
    assert.equal(pageMode("whole", true), "whole");
    assert.equal(pageMode("whole", false), "whole");
    assert.equal(pageMode(undefined, true), "shared");
    assert.equal(pageMode(undefined, false), "whole");
    assert.equal(pageMode("", true), "shared", "an empty value is no choice");
    assert.equal(pageMode("Shared", false), "whole", "values are exact");
});

test("the input claims decode bit by bit, and zero claims nothing", () => {
    const none = decodeClaims(0);
    for (const k of Object.keys(none)) assert.equal(none[k], false, k);
    const names = ["tab", "shiftTab", "wheelUp", "wheelDown", "wheelLeft", "wheelRight"];
    names.forEach((name, bit) => {
        const one = decodeClaims(1 << bit);
        for (const k of names) assert.equal(one[k], k === name, `bit ${bit}: ${k}`);
    });
    const all = decodeClaims(63);
    for (const k of names) assert.equal(all[k], true, k);
});

test("a wheel is claimed by the direction of each moving component", () => {
    const only = (name) => ({ ...decodeClaims(0), [name]: true });
    // DOM signs: a positive deltaY scrolls down, a positive deltaX right.
    assert.equal(wheelClaimed(only("wheelUp"), 0, -100), true);
    assert.equal(wheelClaimed(only("wheelUp"), 0, 100), false);
    assert.equal(wheelClaimed(only("wheelDown"), 0, 100), true);
    assert.equal(wheelClaimed(only("wheelDown"), 0, -100), false);
    assert.equal(wheelClaimed(only("wheelLeft"), -100, 0), true);
    assert.equal(wheelClaimed(only("wheelLeft"), 100, 0), false);
    assert.equal(wheelClaimed(only("wheelRight"), 100, 0), true);
    assert.equal(wheelClaimed(only("wheelRight"), -100, 0), false);
    // A vertical claim says nothing of the horizontal axis, nor the reverse.
    assert.equal(wheelClaimed(only("wheelDown"), 100, 0), false);
    assert.equal(wheelClaimed(only("wheelRight"), 0, 100), false);
    // Mixed deltas: any claimed component claims the event.
    assert.equal(wheelClaimed(only("wheelDown"), 30, 100), true);
    assert.equal(wheelClaimed(only("wheelRight"), 30, 100), true);
    assert.equal(wheelClaimed(only("wheelUp"), 30, 100), false);
    // No movement claims nothing, whatever is open; nothing open claims nothing.
    assert.equal(wheelClaimed(decodeClaims(63), 0, 0), false);
    assert.equal(wheelClaimed(decodeClaims(0), -5, 5), false);
    assert.equal(wheelClaimed(decodeClaims(3), 5, 5), false, "the Tab claims are no wheel claims");
});

// ----------------------------------------------------------------------------
// Key presses, their modifiers and their batches
// ----------------------------------------------------------------------------

const SHIFT = 1;
const CTRL = 2;
const TYPES = true;     // press(typing): a letter, a digit or Space
const NO_TEXT = false;  // any other key, or a key read with Ctrl or Cmd
// One frame: what it writes, then the batch ends.
function frame(b) {
    const m = b.frameModifiers();
    b.written();
    return m;
}

test("a chord at a person's pace is read as it is held", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    assert.equal(frame(b), CTRL);           // Ctrl alone
    assert.equal(b.press(NO_TEXT), false);  // F, in a frame of its own
    assert.equal(frame(b), CTRL);
    b.modifiers(0);                         // F up, Ctrl up
    assert.equal(frame(b), 0);
});

test("a chord let go before its frame keeps its modifier", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    assert.equal(b.press(NO_TEXT), false);
    b.modifiers(0);                         // Ctrl up before the frame
    assert.equal(frame(b), CTRL, "F is read with the Ctrl it was pressed with");
    assert.equal(frame(b), 0, "the release applies from the next frame");
});

test("a tap with no modifier stays without one", () => {
    const b = createKeyBatch();
    assert.equal(b.press(TYPES), false);
    assert.equal(frame(b), 0);
});

test("a modifier let go just after the press, in the same frame, still counts", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    assert.equal(frame(b), CTRL);           // Ctrl held from an earlier frame
    b.press(NO_TEXT);                       // F down, then Ctrl up, before the frame
    b.modifiers(0);
    assert.equal(frame(b), CTRL);
});

test("a modifier pressed after the key is not the key's", () => {
    const b = createKeyBatch();
    b.press(TYPES);                         // F, then Ctrl, before the frame
    b.modifiers(CTRL);
    assert.equal(frame(b), 0, "F has no Ctrl");
    assert.equal(frame(b), CTRL, "Ctrl is held from the next frame");
});

test("a press after a held-back change needs the pending frame first", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    assert.equal(b.press(NO_TEXT), false);  // Ctrl+F
    b.modifiers(0);                         // Ctrl up
    assert.equal(b.press(TYPES), true, "G must wait for Ctrl+F's frame");
    assert.equal(frame(b), CTRL);           // the pending frame, run first
    assert.equal(b.press(TYPES), false);    // G starts the next batch
    assert.equal(frame(b), 0);
});

test("presses that type text share a frame, with the modifiers they share", () => {
    const b = createKeyBatch();
    b.modifiers(SHIFT);
    assert.equal(b.press(TYPES), false);    // Shift+A
    assert.equal(b.press(TYPES), false);    // Shift+B joins it
    assert.equal(frame(b), SHIFT);
});

test("a press that types no text has a frame of its own", () => {
    const b = createKeyBatch();
    assert.equal(b.press(TYPES), false);                // a
    assert.equal(b.press(NO_TEXT), true, "Backspace waits for a's frame");
    frame(b);
    assert.equal(b.press(NO_TEXT), false);              // Backspace starts a batch
    assert.equal(b.press(TYPES), true, "x waits for Backspace's frame");
    frame(b);
    assert.equal(b.press(TYPES), false);                // x starts a batch
    assert.equal(b.press(TYPES), false);                // y joins it
    assert.equal(frame(b), 0);
});

test("two presses that type no text never share a frame", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    assert.equal(b.press(NO_TEXT), false);              // Ctrl+A
    assert.equal(b.press(NO_TEXT), true, "Ctrl+X waits for Ctrl+A's frame");
});

test("a key pressed twice waits for the frame of its first press", () => {
    const b = createKeyBatch();
    assert.equal(b.press(TYPES, false), false);         // a
    assert.equal(b.press(TYPES, true), true, "the second a waits");
    frame(b);
    assert.equal(b.press(TYPES, false), false);         // the second a starts a batch
    assert.equal(b.press(NO_TEXT, false), true);        // Backspace waits
    frame(b);
    assert.equal(b.press(NO_TEXT, false), false);       // Backspace
    assert.equal(b.press(NO_TEXT, true), true, "a second Backspace waits too");
});

test("a modifier change still ends a batch of presses that type text", () => {
    const b = createKeyBatch();
    assert.equal(b.press(TYPES), false);                // a
    b.modifiers(SHIFT);
    assert.equal(b.press(TYPES), true, "Shift+B waits for a's frame");
});

test("a press that cannot wait joins its batch, which then takes no more", () => {
    const b = createKeyBatch();
    assert.equal(b.press(TYPES), false);                // a, during the start-up hold
    assert.equal(b.press(NO_TEXT), true);               // Backspace: no frame can run
    b.join(NO_TEXT);
    assert.equal(b.press(TYPES), true, "x still waits: the batch holds a press that types no text");
    b.join(TYPES);
    assert.equal(frame(b), 0);
    assert.equal(b.press(TYPES), false, "the next batch starts afresh");
});

// Text a key brings with no press of its own (a comma, a keypad digit, an
// input method's commit). The core applies the command chords before a
// frame's text and the text before Backspace and the arrows, so a press that
// types no text shares its frame with no text at all.
test("text typed after a press that types no text waits for that press's frame", () => {
    const b = createKeyBatch();
    assert.equal(b.press(NO_TEXT), false);              // Backspace
    assert.equal(b.text(), true, "the comma waits for Backspace's frame");
    frame(b);
    assert.equal(b.text(), false);                      // the comma, in the next frame
    assert.equal(b.text(), false, "more text joins it");
    assert.equal(b.press(TYPES), false, "and so does a press that types text");
    assert.equal(b.text(), false);
});

test("a press that types no text waits for the text typed before it", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    assert.equal(b.text(), false);                      // a comma
    assert.equal(b.press(NO_TEXT), true, "Ctrl+A waits for the comma's frame");
    assert.equal(frame(b), CTRL, "a frame with no press carries the modifiers held");
    assert.equal(b.press(NO_TEXT), false);              // Ctrl+A starts a batch
    assert.equal(b.text(), true, "text after it waits again");
});

test("text that cannot wait joins its batch", () => {
    const b = createKeyBatch();
    assert.equal(b.text(), false);                      // a comma, during the start-up hold
    assert.equal(b.press(NO_TEXT), true);               // Backspace: no frame can run
    b.join(NO_TEXT);
    assert.equal(b.text(), true);                       // another comma: no frame can run
    b.joinText();
    assert.equal(b.press(TYPES), true, "x still waits: the batch holds a press that types no text");
    assert.equal(frame(b), 0);
    assert.equal(b.text(), false, "the next batch starts afresh");
    assert.equal(b.press(TYPES), false);
});

test("a focus loss lets go of what is held, and an unread press keeps its modifiers", () => {
    const b = createKeyBatch();
    b.modifiers(CTRL);
    b.press(NO_TEXT);
    b.reset();
    assert.equal(frame(b), CTRL, "Ctrl+F keeps its Ctrl");
    assert.equal(frame(b), 0, "nothing is held after it");
    b.modifiers(CTRL);
    b.reset();
    assert.equal(frame(b), 0, "with no press, the frame reads nothing held");
});
