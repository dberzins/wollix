// web_host.test.mjs - the web host's decisions under node --test, without
// a browser: the frame scheduler on a fake clock and fake timers, the command
// key on platform names, the list of kept shortcuts on plain event records, the
// input writer on a plain ArrayBuffer, the advances algorithm on stub
// measures, a shared page's mode and input claims, the keyboard's browser facts
// on plain event records, and a shared page's touch, keyboard and Tab. Run by
// `make test`.

import { test } from "node:test";
import assert from "node:assert/strict";
import {
    createScheduler, createShortcutList, isApplePlatform, writeInputState, fillAdvances, INPUT_OFFSETS,
    pageMode, decodeClaims, wheelClaimed, createKeyboard, createSharedPage, createInputRecord,
    WLX_KEY, WLX_KEY_COUNT, WLX_MOD,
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

const freshInput = () => createInputRecord();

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

// The host's key codes (tools/web_check.py holds them to wollix.h).
const KEY = { ...WLX_KEY, COUNT: WLX_KEY_COUNT };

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
// The keyboard: what the browser's key events become
// ----------------------------------------------------------------------------

function keyboardWith(env = {}) {
    const input = createInputRecord();
    const log = { presses: [], texts: [], clipboard: 0 };
    const keyboard = createKeyboard({
        input,
        press: (key, mods) => log.presses.push([key, mods]),
        text: (text) => log.texts.push(text),
        keeps: env.keeps || (() => false),
        proxyFocused: env.proxyFocused || (() => false),
        tabLeaves: env.tabLeaves || (() => false),
        clipboard: () => { log.clipboard++; },
    });
    return { keyboard, input, log };
}

// A key event record, as the browser hands it over.
function keyEvent(code, key, more = {}) {
    const e = { code, key, repeat: false, isComposing: false, keyCode: 0, shiftKey: false,
                ctrlKey: false, altKey: false, metaKey: false, prevented: false, ...more };
    e.preventDefault = () => { e.prevented = true; };
    return e;
}

test("a press reaches the queue with its own event's modifiers, and its text after it", () => {
    const { keyboard, input, log } = keyboardWith();
    const e = keyEvent("KeyA", "A", { shiftKey: true });
    keyboard.keydown(e);
    assert.deepEqual(log.presses, [[WLX_KEY.A, WLX_MOD.SHIFT]]);
    assert.deepEqual(log.texts, ["A"]);
    assert.equal(input.keysDown[WLX_KEY.A], 1);
    assert.equal(input.modifiers, WLX_MOD.SHIFT);
    assert.equal(e.prevented, true);
});

test("a held key's repeat is no press", () => {
    const { keyboard, input, log } = keyboardWith();
    keyboard.keydown(keyEvent("Backspace", "Backspace"));
    keyboard.keydown(keyEvent("Backspace", "Backspace", { repeat: true }));
    assert.equal(log.presses.length, 1);
    assert.equal(input.keysRepeated[WLX_KEY.BACKSPACE], 1);
});

test("a key still down is pressed again only with Cmd held, which macOS sends no key-up under", () => {
    const { keyboard, log } = keyboardWith();
    keyboard.keydown(keyEvent("KeyZ", "z", { ctrlKey: true }));
    keyboard.keydown(keyEvent("KeyZ", "z", { ctrlKey: true }));
    assert.equal(log.presses.length, 1, "Ctrl+Z with no release between is one press");
    keyboard.keyup(keyEvent("KeyZ", "z", { ctrlKey: true }));
    keyboard.keydown(keyEvent("KeyZ", "z", { metaKey: true }));
    keyboard.keydown(keyEvent("KeyZ", "z", { metaKey: true }));
    assert.equal(log.presses.length, 3, "Cmd+Z twice is two presses");
});

test("Cmd going up lets go of every key", () => {
    const { keyboard, input } = keyboardWith();
    keyboard.keydown(keyEvent("KeyZ", "z", { metaKey: true }));
    assert.equal(input.keysDown[WLX_KEY.Z], 1);
    keyboard.keyup(keyEvent("MetaLeft", "Meta"));
    assert.equal(input.keysDown[WLX_KEY.Z], 0);
    assert.equal(input.modifiers, 0);
});

test("a focus loss lets go of what is held once a frame has read it", () => {
    const { keyboard, input } = keyboardWith();
    keyboard.keydown(keyEvent("KeyF", "f", { ctrlKey: true }));
    keyboard.focusLost();
    assert.equal(input.keysDown[WLX_KEY.F], 1, "the frame still reads Ctrl+F");
    assert.equal(input.modifiers, WLX_MOD.CTRL);
    assert.equal(keyboard.frameWritten(), true);
    assert.equal(input.keysDown[WLX_KEY.F], 0);
    assert.equal(input.modifiers, 0);
    assert.equal(keyboard.frameWritten(), false, "once");
    keyboard.focusLost();
    assert.equal(keyboard.frameWritten(), false, "nothing held: nothing to let go");
});

test("a key the input method consumed is the composition's", () => {
    const { keyboard, input, log } = keyboardWith();
    keyboard.keydown(keyEvent("KeyA", "a", { isComposing: true }));
    keyboard.keydown(keyEvent("Enter", "Enter", { keyCode: 229 }));
    assert.deepEqual(log.presses, []);
    assert.deepEqual(log.texts, []);
    assert.equal(input.keysDown[WLX_KEY.A], 0);
});

test("the browser keeps its shortcuts and F-keys unless the application names them", () => {
    let kept = false;
    const { keyboard } = keyboardWith({ keeps: () => kept });
    const ctrlF = keyEvent("KeyF", "f", { ctrlKey: true });
    const f5 = keyEvent("F5", "F5");
    const left = keyEvent("ArrowLeft", "ArrowLeft");
    for (const e of [ctrlF, f5, left]) keyboard.keydown(e);
    assert.deepEqual([ctrlF.prevented, f5.prevented, left.prevented], [false, false, true]);
    kept = true;
    const ctrlFKept = keyEvent("KeyF", "f", { ctrlKey: true });
    keyboard.keyup(keyEvent("KeyF", "f"));
    keyboard.keydown(ctrlFKept);
    assert.equal(ctrlFKept.prevented, true);
});

test("with the text proxy focused, a printable key reaches the proxy and types through it", () => {
    const { keyboard, log } = keyboardWith({ proxyFocused: () => true });
    const e = keyEvent("KeyA", "a");
    keyboard.keydown(e);
    assert.equal(e.prevented, false);
    assert.deepEqual(log.presses, [[WLX_KEY.A, 0]]);
    assert.deepEqual(log.texts, [], "the proxy's input event brings the text");
});

test("punctuation the key map does not name is the application's text", () => {
    const { keyboard, log } = keyboardWith();
    const e = keyEvent("Slash", "/");
    keyboard.keydown(e);
    assert.equal(e.prevented, true);
    assert.deepEqual(log.presses, []);
    assert.deepEqual(log.texts, ["/"]);
});

test("copy and cut run their frames inside the key event", () => {
    const { keyboard, log } = keyboardWith();
    keyboard.keydown(keyEvent("KeyC", "c", { ctrlKey: true }));
    keyboard.keydown(keyEvent("KeyX", "x", { ctrlKey: true }));
    keyboard.keydown(keyEvent("KeyV", "v", { ctrlKey: true }));
    assert.equal(log.clipboard, 2);
});

test("a shared page's Tab left to the browser goes no further", () => {
    const { keyboard, input, log } = keyboardWith({ tabLeaves: (e) => e.key === "Tab" });
    const e = keyEvent("Tab", "Tab", { shiftKey: true });
    keyboard.keydown(e);
    assert.deepEqual(log.presses, []);
    assert.equal(e.prevented, false);
    assert.equal(input.keysDown[WLX_KEY.TAB], 0);
    assert.equal(input.modifiers, WLX_MOD.SHIFT, "its modifiers are still read");
});

// ----------------------------------------------------------------------------
// A shared page: touch, the keyboard coming and going, Tab
// ----------------------------------------------------------------------------

function sharedPageWith() {
    const input = createInputRecord({ keyboardAway: true });
    const log = { buttons: [], touchAction: [], focusLost: 0, wakes: 0 };
    const page = createSharedPage({
        input,
        setButton: (button, down) => log.buttons.push([button, down]),
        setTouchAction: (value) => log.touchAction.push(value),
        focusLost: () => { log.focusLost++; },
        wake: () => { log.wakes++; },
    });
    return { page, input, log };
}
const touch = (button = 0) => ({ pointerType: "touch", button });
const mouse = (button = 0) => ({ pointerType: "mouse", button });

test("a shared canvas starts with the page's panning", () => {
    const { log } = sharedPageWith();
    assert.deepEqual(log.touchAction, ["pan-x pan-y pinch-zoom"]);
});

test("a touch press is held back, and a tap delivers it, released after the next frame", () => {
    const { page, input, log } = sharedPageWith();
    page.pointerDown(touch());
    assert.deepEqual(log.buttons, [], "the browser may still take it as a swipe");
    assert.equal(input.keyboardAway, true);
    page.pointerUp(touch());
    assert.deepEqual(log.buttons, [[0, true]]);
    assert.equal(input.keyboardAway, false);
    assert.deepEqual(log.touchAction.at(-1), "none", "the tap engages the canvas");
    assert.equal(page.frameWritten(), true);
    assert.deepEqual(log.buttons.at(-1), [0, false]);
    assert.equal(page.frameWritten(), false);
});

test("once engaged, a touch press is delivered at once, until a press lands elsewhere", () => {
    const { page, log } = sharedPageWith();
    page.pointerDown(touch());
    page.pointerUp(touch());
    page.frameWritten();
    log.buttons.length = 0;
    page.pointerDown(touch());
    assert.deepEqual(log.buttons, [[0, true]]);
    page.pressElsewhere();
    assert.deepEqual(log.touchAction.at(-1), "pan-x pan-y pinch-zoom");
});

test("a swipe the page took delivers nothing", () => {
    const { page, log } = sharedPageWith();
    page.pointerDown(touch());
    page.pointerCancel();
    page.pointerUp(touch());
    assert.deepEqual(log.buttons, [[0, false]], "only the release of a press never made");
});

test("a mouse press is delivered at once and brings the keyboard back", () => {
    const { page, input, log } = sharedPageWith();
    page.pointerDown(mouse());
    assert.deepEqual(log.buttons, [[0, true]]);
    assert.equal(input.keyboardAway, false);
});

// Not decided yet: a press whose focus never arrives (a page that cancels the
// canvas's mousedown) leaves the keyboard here until a blur says otherwise.
test("a press brings the keyboard back before its focus, and nothing takes it away again but a blur", () => {
    const { page, input } = sharedPageWith();
    page.pointerDown(mouse());
    assert.equal(input.keyboardAway, false);
    page.pointerUp(mouse());
    assert.equal(input.keyboardAway, false);
});

test("the Tab that brought the focus in is delivered with its keyup, unless a key came first", () => {
    const { page, input } = sharedPageWith();
    page.canvasFocused();
    assert.equal(input.keyboardAway, false);
    assert.equal(page.tabUp({}), true);
    assert.equal(page.tabUp({}), false, "once");
    page.canvasFocused();
    page.keyDown();
    assert.equal(page.tabUp({}), false);
    page.canvasFocused();
    assert.equal(page.tabUp({ altKey: true }), false, "Alt+Tab brought the window back");
});

test("the keyboard leaving lets go of the keys, sets it away and pans again", () => {
    const { page, input, log } = sharedPageWith();
    page.pointerDown(touch());
    page.pointerUp(touch());
    page.tabLeft();
    assert.equal(page.leavingByTab(), true);
    page.keyboardLeft();
    assert.equal(input.keyboardAway, true);
    assert.equal(log.focusLost, 1);
    assert.equal(log.wakes, 1);
    assert.equal(page.leavingByTab(), false);
    assert.deepEqual(log.touchAction.at(-1), "pan-x pan-y pinch-zoom");
    page.keyboardLeft();
    assert.equal(log.focusLost, 1, "away already: nothing more");
});
