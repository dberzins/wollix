#!/usr/bin/env python3
"""The web host's text measuring, checked in a real browser.

`make web-check` builds web/checks/text_check.c with the published modules'
flags and runs this script from the repository root. It assembles a
temporary site (the host, a generated page, the module), serves it on
127.0.0.1, and runs each scenario in headless Chrome over the DevTools
protocol. Firefox, when installed, runs the accuracy and shapes scenarios too:
its page posts the results back to the server, so no Firefox protocol is needed.

Scenarios:
  host-tables  no browser: the values the host keeps by hand in
               web/wollix_wasm.js against the C side. INPUT_OFFSETS, the
               struct size and the two text capacities against the asserts
               in wollix_wasm.h (which the compiler holds to the struct),
               every WLX_Input_State field asserted, and WLX_KEY,
               WLX_KEY_COUNT and WLX_MOD against the enums in wollix.h
  spacing      whole-string measures at spacing 3 and -1 against spacing 0:
               the difference must be one gap between characters, n - 1 for
               n characters (Raylib's model), per face, at 14 px
  accuracy     measure_text_advances against whole-prefix measures at every
               unit end of three text sets (text_check.c), per face and size
  page-move    Page Down through a 10 MiB log in a read-only wlx_editor: the
               time inside the host's measuring imports in the frames that
               bring a page of lines into view
  unchanged    resting frames with the editor focused (the caret blinks):
               whole-string measure calls that cross into the host
  scale        every line of the three sets measured whole at pixel ratios
               1 and 2: the widths must not depend on the ratio, because the
               web adapter's measurement cache is cleared one frame after a
               content-scale change
  nocache      the accuracy scenario again on a module built with the
               measurement cache compiled out (--module-nocache)
  startup      a face loaded in the module's init is measured from the first
               frame: "0" at 14 px is a JetBrains Mono cell. Also with the
               face held 1.5 s while init asks for a frame, and while the
               driver presses Ctrl+C (the clipboard runs a frame of its own)
  zoom         the page at pixel ratio 1, then at ratio 1.25 with the same
               canvas backing size (1024x640 CSS px): the canvas transform
               must scale by the new ratio, though the canvas was not resized
  late-load    a face loaded on frame 10, whose file the server delays, swaps
               in while the loop rests: one text environment change, frames
               again, then rest
  failed-load  a missing font file: one console report, the default face's
               widths, no frames afterwards
  keys         keys sent to the page, read back from the input state each frame
               hands the module: a key whose release the page never sees (the
               browser's focus went elsewhere) is let go, after the frame that
               reads it with its modifier, and is reported again at its next
               press; so is a key used with Cmd, whose release macOS does not
               report, while Cmd stays down and after it comes up; text typed
               with no field focused is kept from the browser, punctuation
               included, and Ctrl chords and F keys are not; a press is read
               with the modifiers it was made with, when a modifier is let go
               or pressed before its frame, and a press after such a change
               gets a frame of its own
  shortcuts    the same for a module that names keys (wlx_wasm_keep_shortcut):
               those are kept from the browser and no others, in every
               combination of modifiers that wlx_mod_command_down takes for the
               command key; C, X and V are refused and copying works; what is
               typed after Ctrl+F reaches the field. Then again in a browser that
               says it runs on a Mac, where the command key is Cmd: the host and
               the core learn it in two places, and a fix in one of them alone
               shows nowhere else
  clipboard    what the browser's copy and cut events are given: a selection
               copied or cut by the key just pressed, and nothing else. Not the
               text of an earlier copy, of a paste or of the application's own
               button when nothing is selected, when a password is or when no
               field has the focus, and not without a key; pasting still gets it
  shared       a page Wollix shares with other HTML, in an iframe (framed.html)
               and beside it (beside.html), with trusted keys, wheels and
               touches: Tab and Shift+Tab come in and land on the first or last
               stop, and leave past them, from a text field too; an HTML field
               beside a focused Wollix field takes typing and keeps the focus;
               Space and the arrows on an HTML button stay the browser's; a
               click brings the keyboard back; with data-wlx-page="whole" a
               framed canvas keeps Tab as before; a canvas focused before the
               module loads has the keyboard, and a press whose focus comes late
               still focuses its field; a context bound again claims
               nothing until it pushes; the wheel scrolls the list short of its
               end, the page at its end, over empty canvas and with Ctrl held,
               and a scroll gesture that starts on the page stays the page's; a
               swipe pans the page and presses nothing, a tap or a pen engages
               the canvas, and the keyboard leaving or a press elsewhere lets go
  shapes       outlines and lines of every thickness, read back from the canvas:
               below 1 px as wide as 1 px and fainter, nothing at 0 or less, and
               at half its box or more an outline fills the box and stays in it;
               and textures with a negative source height, upside down: whole, a
               part of one, tinted and see-through, a large one included
  imports      the published modules (--published) import no font import and not
               keep_shortcut; the check module, which uses both, does
  first-frame  the editor's first frame, and the measuring inside it
               (reported, never bounded)

Faces (text_check.c): 0 is the default face, the browser's sans-serif; 1 is
JetBrains Mono, served beside the page with its licence. The accuracy,
page-move, unchanged and scale scenarios run for both.

Every bound is listed in BOUNDS with whether it is enforced. A bound the
host does not meet yet is reported and does not fail the run; it is
switched on in the commit that makes the host meet it.

Usage: python3 tools/web_check.py [--module PATH] [--module-nocache PATH]
                                  [--published PATH,PATH] [--report] [--no-firefox]
       python3 tools/web_check.py --serve [--module PATH]
       python3 tools/web_check.py --host-tables
  --report      print every number, enforce no bound
  --no-firefox  skip the Firefox runs
  --serve       run no scenario: serve the check pages on 127.0.0.1 and print
                their addresses, to look at them in a browser (Ctrl-C stops)
  --host-tables run only the comparison of the host's tables with the C side
                (no browser, no module); make test runs it
Environment: WEB_CHECK_CHROME, WEB_CHECK_FIREFOX name the browser binaries.
Exit status: 0 all enforced bounds hold, 1 a bound failed, 2 the check could
not run. Python 3, standard library only.
"""
import base64
import functools
import re
import http.server
import json
import os
import shutil
import signal
import socket
import statistics
import struct
import subprocess
import sys
import tempfile
import threading
import time
import types
import urllib.parse
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
W, H = 1280, 800
EDITOR_X, EDITOR_Y = 640, 400      # a point inside the editor's text
SIZES = (14, 16)
FACES = (0, 1)                     # text_check.c face indices to check
PAGE_DOWNS = 60
# A frame that measured advances for this many runs brought a page of lines
# into view (a 1280x800 window shows about 53).
PAGE_MOVE_RUNS = 20
# The fonts served beside the page. A request with a "delay" query is held
# that many seconds (DELAY_MAX at most): text_check.c delays its start-up
# face by 0.5 s, inside the host's start-up wait, and its late face by
# LATE_DELAY, which it asks for on LATE_FRAME.
FONT_FILES = ("JetBrainsMono-Regular.ttf", "JetBrainsMono-Bold.ttf", "JetBrainsMono-OFL.txt")
DELAY_MAX = 5.0
LATE_DELAY = 2.0
LATE_FRAME = 10
MONO_CELL = 8.4                    # px, a JetBrains Mono cell at 14 px
SOCKET_TIMEOUT = 120.0             # s, one DevTools read or write
# Imports a module takes only when it uses the call behind them.
OPT_IN_IMPORTS = ("font_load", "font_unload", "font_generation", "keep_shortcut")

# name: (bound, enforced)
BOUNDS = {
    "accuracy": (0.01, True),        # px, worst unit edge
    "page-move": (15.0, True),       # ms, median of the page-moving frames
    "page-move-mono": (5.0, True),   # the same, in JetBrains Mono (additive)
    "startup": (0.01, True),         # px, first frame's "0" against a cell
    "zoom": (0.001, True),           # the canvas transform's scale against the ratio
    "unchanged": (0, True),          # measure crossings in a resting frame
    "scale": (0.01, True),           # px, widths at ratio 2 against ratio 1
    "spacing": (0.01, True),         # px, a spaced measure against (n - 1) gaps
}

# Installed by the page before the host loads: counts every import call per
# frame, times the measuring imports, configures the module before the host
# calls its init export, and runs the accuracy scenario after the first frame.
HOOK = r"""
(() => {
  const q = new URLSearchParams(location.search);
  const W = window.__wc = { frames: [], ready: false, result: null, error: null,
                            scenario: q.get("scenario") || "editor",
                            face: Number(q.get("face") || 0) };
  const SCENARIOS = { accuracy: 1, editor: 2, fonts: 3, "fonts-schedule": 4, "fonts-copy": 5,
                      shortcuts: 6, clipboard: 7, shared: 8, shapes: 9 };
  const orig = WebAssembly.instantiateStreaming;
  WebAssembly.instantiateStreaming = async (src, imports) => {
    let counts = {}, measureMs = 0;
    for (const k of Object.keys(imports.wlx)) {
      const f = imports.wlx[k];
      if (typeof f !== "function") continue;
      imports.wlx[k] = k.startsWith("measure")
        ? (...a) => { counts[k] = (counts[k] || 0) + 1; const t = performance.now();
                      const v = f(...a); measureMs += performance.now() - t; return v; }
        : (...a) => { counts[k] = (counts[k] || 0) + 1; return f(...a); };
    }
    const r = await orig.call(WebAssembly, src, imports);
    const ex = r.instance.exports;
    W.ex = ex;
    ex.check_configure(SCENARIOS[W.scenario], W.face);
    const wrapped = Object.assign({}, ex);   // the exports object is frozen
    wrapped.wlx_wasm_frame = (...a) => {
      counts = {}; measureMs = 0;
      const t = performance.now();
      const v = ex.wlx_wasm_frame(...a);
      if (W.keys) W.keys.read(ex);
      W.frames.push({ d: performance.now() - t, m: measureMs, c: counts });
      if (W.frames.length === 1) setTimeout(afterFirstFrame, 0);
      return v;
    };
    return { module: r.module, instance: { exports: wrapped } };
  };
  // What each cell of the drawing holds: the light in it (in whole pixels), the
  // brightest value, the light outside the 40 px box 12 px inside it, and the
  // value at the middle.
  function readCells(cols, rows, cell) {
    const canvas = document.getElementById("wlx-canvas");
    if (canvas.width !== innerWidth) throw new Error("the canvas is not at pixel ratio 1");
    const px = canvas.getContext("2d").getImageData(0, 0, cols * cell, rows * cell).data;
    const at = (x, y) => px[(y * cols * cell + x) * 4];
    const out = [];
    for (let row = 0; row < rows; row++) for (let col = 0; col < cols; col++) {
      const m = { light: 0, top: 0, outside: 0, middle: 0 };
      for (let y = 0; y < cell; y++) for (let x = 0; x < cell; x++) {
        const v = at(col * cell + x, row * cell + y);
        m.light += v / 255;
        m.top = Math.max(m.top, v);
        if (x < 12 || x >= 52 || y < 12 || y >= 52) m.outside += v / 255;
      }
      m.middle = at(col * cell + cell / 2, row * cell + cell / 2);
      m.corner = at(col * cell + 12, row * cell + 12);
      out.push(m);
    }
    return out;
  }
  // The color in the middle of each quarter, top to bottom, of the 40 px box in
  // each cell of one row.
  function readBands(cols, row, cell) {
    const g = document.getElementById("wlx-canvas").getContext("2d");
    return Array.from({ length: cols }, (_, col) => [5, 15, 25, 35].map((y) =>
      Array.from(g.getImageData(col * cell + cell / 2, row * cell + 12 + y, 1, 1).data.slice(0, 3))));
  }
  function afterFirstFrame() {
    try {
      if (W.scenario === "accuracy") {
        const faces = (q.get("faces") || "0").split(",").map(Number);
        const rows = [];
        for (const face of faces) for (const size of [14, 16]) {
          const worst = W.ex.check_accuracy(face, size);
          rows.push({ face, size, worst, units: W.ex.check_units(),
                      short: W.ex.check_short_fills(), set: W.ex.check_worst_set(),
                      line: W.ex.check_worst_line(), unit: W.ex.check_worst_unit() });
        }
        W.result = { accuracy: rows };
      }
      if (W.scenario === "shapes")
        W.result = { shapes: readCells(8, 6, 64), textures: readBands(7, 4, 64) };
    } catch (e) { W.error = String(e && e.stack || e); }
    W.ready = true;
    if (q.get("post") === "1") {
      fetch("/result", { method: "POST", body: JSON.stringify(
        { result: W.result, error: W.error, ua: navigator.userAgent }) });
    }
  }
})();
"""

PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Wollix text check</title>
<style>
* { margin: 0; padding: 0; box-sizing: border-box; }
html, body { width: 100%%; height: 100%%; overflow: hidden; background: #121212; }
canvas { display: block; width: 100%%; height: 100%%; }
</style>
</head>
<body>
<canvas id="wlx-canvas"></canvas>
<script>{ const p = new URLSearchParams(location.search).get("page");
  if (p) document.getElementById("wlx-canvas").dataset.wlxPage = p; }</script>
<script>%s</script>
<script>window.WLX_WASM_FILE =
    new URLSearchParams(location.search).get("module") || "text_check.wasm";</script>
<script type="module" src="wollix_wasm.js"></script>
</body>
</html>
"""


class SetupError(Exception):
    pass


# ---- A minimal DevTools protocol client -------------------------------------

class WebSocket:
    def __init__(self, url):
        hostport, path = url[len("ws://"):].split("/", 1)
        host, port = hostport.split(":")
        # A page stuck in script must not hang the check: every read and
        # write gives up after SOCKET_TIMEOUT.
        self.s = socket.create_connection((host, int(port)), timeout=SOCKET_TIMEOUT)
        key = base64.b64encode(os.urandom(16)).decode()
        self.s.sendall(("GET /%s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\n"
                        "Connection: Upgrade\r\nSec-WebSocket-Key: %s\r\n"
                        "Sec-WebSocket-Version: 13\r\n\r\n" % (path, hostport, key)).encode())
        head = b""
        while b"\r\n\r\n" not in head:
            head += self.s.recv(4096)
        self.buf = head.split(b"\r\n\r\n", 1)[1]

    def send(self, text):
        data = text.encode()
        hdr = bytearray([0x81])
        n = len(data)
        if n < 126:
            hdr.append(0x80 | n)
        elif n < 65536:
            hdr.append(0x80 | 126)
            hdr += struct.pack(">H", n)
        else:
            hdr.append(0x80 | 127)
            hdr += struct.pack(">Q", n)
        mask = os.urandom(4)
        hdr += mask
        self.s.sendall(bytes(hdr) + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

    def _read(self, n):
        while len(self.buf) < n:
            chunk = self.s.recv(1 << 16)
            if not chunk:
                raise EOFError("websocket closed")
            self.buf += chunk
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def recv(self):
        msg = b""
        while True:
            b0, b1 = self._read(2)
            n = b1 & 0x7F
            if n == 126:
                n = struct.unpack(">H", self._read(2))[0]
            elif n == 127:
                n = struct.unpack(">Q", self._read(8))[0]
            if b1 & 0x80:
                self._read(4)
            payload = self._read(n)
            if b0 & 0x0F in (0x9, 0xA):
                continue
            msg += payload
            if b0 & 0x80:
                return msg.decode()


class CDP:
    def __init__(self, ws_url):
        self.ws = WebSocket(ws_url)
        self.next_id = 0
        self.console = []

    def call(self, method, **params):
        self.next_id += 1
        mid = self.next_id
        self.ws.send(json.dumps({"id": mid, "method": method, "params": params}))
        while True:
            m = json.loads(self.ws.recv())
            if m.get("method") == "Runtime.consoleAPICalled":
                args = m["params"].get("args", [])
                self.console.append(" ".join(str(a.get("value", a.get("description", "")))
                                             for a in args))
            elif m.get("method") == "Runtime.exceptionThrown":
                d = m["params"]["exceptionDetails"]
                self.console.append("exception: " + d.get("exception", {}).get(
                    "description", d.get("text", "")))
            if m.get("id") == mid:
                if "error" in m:
                    raise SetupError("%s: %s" % (method, m["error"]))
                return m.get("result", {})

    def js(self, expr):
        r = self.call("Runtime.evaluate", expression="JSON.stringify(%s)" % expr,
                      returnByValue=True, awaitPromise=True)
        v = r.get("result", {}).get("value")
        return None if v is None else json.loads(v)

    def wait(self, seconds):
        end = time.time() + seconds
        while time.time() < end:          # keep reading so events do not pile up
            self.call("Runtime.evaluate", expression="0")
            time.sleep(0.05)

    def wait_for(self, expr, seconds, what):
        end = time.time() + seconds
        while time.time() < end:
            if self.js(expr):
                return
            time.sleep(0.1)
        raise SetupError("%s did not happen within %d s; console: %s"
                         % (what, seconds, "; ".join(self.console[-5:]) or "empty"))

    def key(self, key, vk):
        for kind in ("keyDown", "keyUp"):
            self.call("Input.dispatchKeyEvent", type=kind, key=key, code=key,
                      windowsVirtualKeyCode=vk, nativeVirtualKeyCode=vk)

    def click(self, x, y):
        self.call("Input.dispatchMouseEvent", type="mouseMoved", x=x, y=y)
        self.call("Input.dispatchMouseEvent", type="mousePressed", x=x, y=y,
                  button="left", clickCount=1)
        self.wait(0.1)
        self.call("Input.dispatchMouseEvent", type="mouseReleased", x=x, y=y,
                  button="left", clickCount=1)


# ---- Site, server, browsers -----------------------------------------------------

class Handler(http.server.SimpleHTTPRequestHandler):
    posted = None
    got = None

    def log_message(self, *a, **k):
        pass

    def do_GET(self):
        query = urllib.parse.parse_qs(urllib.parse.urlsplit(self.path).query)
        if "delay" in query:
            time.sleep(min(float(query["delay"][0]), DELAY_MAX))
        try:
            super().do_GET()
        except (BrokenPipeError, ConnectionResetError):
            pass        # the page navigated away mid-response

    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        Handler.posted = json.loads(self.rfile.read(n).decode("utf-8"))
        self.send_response(204)
        self.end_headers()
        Handler.got.set()


# A page Wollix shares: the check page in an iframe between HTML controls, the
# page around it taller than the window so it can scroll. framed.html?page=whole
# asks the canvas for the full-page behaviour; face=1 asks for buttons only.
FRAMED = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Wollix in a frame</title>
<style>
body { margin: 8px; font: 14px sans-serif; background: #eee; }
iframe { display: block; width: 640px; height: 400px; border: 0; }
.tall { height: 2000px; }
</style>
</head>
<body>
<p><button id="before">before</button> <input id="html_field" aria-label="a field of the page"></p>
<iframe id="frame" title="Wollix"></iframe>
<p><button id="after">after</button></p>
<div class="tall"></div>
<script>
const q = new URLSearchParams(location.search);
const inner = new URLSearchParams({ scenario: "shared", face: q.get("face") || "0" });
if (q.get("page")) inner.set("page", q.get("page"));
document.getElementById("frame").src = "index.html?" + inner;
</script>
</body>
</html>
"""

# The canvas beside HTML in one page, told by its attribute that it shares it.
# beside.html?early=1 focuses the canvas before the module loads; late=1 gives
# it the focus 150 ms after a press on it, as Firefox may into a frame.
BESIDE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Wollix beside HTML</title>
<style>
body { margin: 8px; font: 14px sans-serif; background: #eee; }
canvas { display: block; width: 640px; height: 400px; }
.tall { height: 2000px; }
</style>
</head>
<body>
<p><button id="before">before</button> <input id="html_field" aria-label="a field of the page"></p>
<canvas id="wlx-canvas" data-wlx-page="shared"></canvas>
<script>{ const q = new URLSearchParams(location.search), c = document.getElementById("wlx-canvas");
  if (q.get("early")) { c.tabIndex = 0; c.focus(); }
  if (q.get("late")) window.addEventListener("mousedown", (e) => {
    if (e.target === c && document.activeElement !== c) {
      e.preventDefault(); setTimeout(() => c.focus(), 150); } }, true); }</script>
<p><button id="after">after</button>
<span id="keeps_focus" onmousedown="event.preventDefault()">a toolbar that keeps the focus</span></p>
<div class="tall"></div>
<script>%s</script>
<script>window.WLX_WASM_FILE = "text_check.wasm";</script>
<script type="module" src="wollix_wasm.js"></script>
</body>
</html>
"""


def make_site(module, nocache=None):
    site = tempfile.mkdtemp(prefix="wlx_web_check_")
    shutil.copy(os.path.join(ROOT, "web", "wollix_wasm.js"), site)
    shutil.copy(module, os.path.join(site, "text_check.wasm"))
    if nocache:
        shutil.copy(nocache, os.path.join(site, "text_check_nocache.wasm"))
    for name in FONT_FILES:
        shutil.copy(os.path.join(ROOT, "demos", "assets", name), site)
    with open(os.path.join(site, "index.html"), "w") as f:
        f.write(PAGE % HOOK)
    with open(os.path.join(site, "framed.html"), "w") as f:
        f.write(FRAMED)
    with open(os.path.join(site, "beside.html"), "w") as f:
        f.write(BESIDE % HOOK)
    return site


def serve(site):
    Handler.got = threading.Event()
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0),
                                          functools.partial(Handler, directory=site))
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


def find_binary(env, names):
    if os.environ.get(env):
        return os.environ[env]
    for n in names:
        p = shutil.which(n)
        if p:
            return p
    return None


def stop(proc):
    try:
        os.killpg(proc.pid, signal.SIGTERM)
        proc.wait(10)
    except ProcessLookupError:
        pass
    except subprocess.TimeoutExpired:
        os.killpg(proc.pid, signal.SIGKILL)
        proc.wait()


class Chrome:
    def __init__(self, binary):
        self.profile = tempfile.mkdtemp(prefix="wlx_web_check_chrome_")
        s = socket.socket()
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
        s.close()
        self.proc = subprocess.Popen(
            [binary, "--headless=new", "--remote-debugging-port=%d" % port,
             "--user-data-dir=" + self.profile, "--no-first-run",
             "--no-default-browser-check", "--window-size=%d,%d" % (W, H), "about:blank"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        # The caller holds no reference until this returns: whatever fails
        # from here on stops the browser and removes its profile first.
        try:
            self._connect(port, binary)
        except BaseException:
            self.close()
            raise

    def _connect(self, port, binary):
        ws = None
        for _ in range(150):
            try:
                targets = json.load(urllib.request.urlopen("http://127.0.0.1:%d/json/list" % port))
                pages = [t for t in targets if t.get("type") == "page"]
                if pages:
                    ws = pages[0]["webSocketDebuggerUrl"]
                    break
            except OSError:
                pass
            time.sleep(0.1)
        if ws is None:
            raise SetupError("Chrome did not start (%s)" % binary)
        self.cdp = CDP(ws)
        c = self.cdp
        c.call("Page.enable")
        c.call("Runtime.enable")
        c.call("Emulation.setDeviceMetricsOverride", width=W, height=H,
               deviceScaleFactor=1, mobile=False)
        self.version = c.call("Browser.getVersion").get("product", "Chrome")

    def open(self, url, scale=1):
        self.cdp.call("Emulation.setDeviceMetricsOverride", width=W, height=H,
                      deviceScaleFactor=scale, mobile=False)
        self.cdp.console = []
        self.cdp.call("Page.navigate", url=url)
        self.cdp.wait_for("window.__wc && window.__wc.ready", 120, "the first frame")
        err = self.cdp.js("window.__wc.error")
        if err:
            raise SetupError("page error: " + err)

    def close(self):
        stop(self.proc)
        shutil.rmtree(self.profile, ignore_errors=True)


def run_firefox(binary, base_url, query):
    """One page in a fresh Firefox; the browser's name and what the page posted."""
    # A snap Firefox has a private /tmp; its own common directory is reachable.
    snap_common = os.path.expanduser("~/snap/firefox/common")
    profile = tempfile.mkdtemp(prefix="wlx_web_check_firefox_",
                               dir=snap_common if os.path.isdir(snap_common) else None)
    Handler.posted = None
    Handler.got.clear()
    url = "%s?%s&post=1" % (base_url, query)
    proc = subprocess.Popen([binary, "--headless", "--no-remote", "--profile", profile,
                             "--window-size=%d,%d" % (W, H), url],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            start_new_session=True)
    try:
        if not Handler.got.wait(180):
            raise SetupError("Firefox posted no result within 180 s")
    finally:
        stop(proc)
        shutil.rmtree(profile, ignore_errors=True)
    p = Handler.posted
    if p.get("error"):
        raise SetupError("Firefox page error: " + p["error"])
    return p["ua"], p["result"]


# ---- Scenarios and the report -------------------------------------------------------

class Report:
    def __init__(self, enforce):
        self.enforce = enforce
        self.failed = 0

    def line(self, name, browser, detail, value=None, bound=None, higher_is_worse=True):
        verdict = ""
        key = bound or name
        if key in BOUNDS and value is not None:
            limit, enforced = BOUNDS[key]
            ok = value <= limit if higher_is_worse else value >= limit
            if not enforced or not self.enforce:
                verdict = "  [bound %s: %s, reported]" % (limit, "met" if ok else "not met")
            elif ok:
                verdict = "  [bound %s] ok" % limit
            else:
                verdict = "  [bound %s] FAILED" % limit
                self.failed += 1
        print("%-11s %-8s %s%s" % (name, browser, detail, verdict))

    def failure(self, name, browser, detail):
        print("%-11s %-8s %s  FAILED" % (name, browser, detail))
        self.failed += 1


# text_check.c draws one row a shape and one column a thickness.
# The fifth row holds the textures and, last, a box with a roundness below 0.
SHAPE_ROWS = (("square outline", 0.0), ("rounded outline", 10.0), ("circle outline", 20.0), ("line", None),
              None, ("outline of small corners", 5.0))
SHAPE_THICK = (2.0, 1.0, 0.5, 0.0, -1.0, 15.0, 30.0, 50.0)


def shapes_rows(report, browser, cells):
    """Each cell's light against the shape's area: an outline of a 40 px box with
    the corner radius of its row, or a 40 px line. A browser's anti-aliasing takes
    up to 13 % off a 1 px arc. The box's corner pixel is lit where the corner is
    square, and only there."""
    bad = 0
    for i, m in enumerate(cells):
        row, asked = SHAPE_ROWS[i // len(SHAPE_THICK)], SHAPE_THICK[i % len(SHAPE_THICK)]
        if row is None:
            if i % len(SHAPE_THICK) == len(SHAPE_THICK) - 1 and (abs(m["light"] - 1600) > 1 or m["corner"] != 255):
                bad += 1
                report.failure("shapes", browser, "a box with a roundness below 0: light %.1f for 1600, "
                               "corner %d" % (m["light"], m["corner"]))
            continue
        name, r = row
        if r is None and asked > 2.0:
            continue
        t, alpha = max(asked, 1.0), min(max(asked, 0.0), 1.0)
        if r is None:
            area = 40.0 * t
        else:
            hole, inner = max(40.0 - 2.0 * t, 0.0), max(r - t, 0.0)
            area = 1600.0 - 0.8584 * r * r - (hole * hole - 0.8584 * inner * inner)
        filled = r is not None and asked >= 20.0
        ok = (abs(m["light"] - area * alpha) <= (0.03 if t > 1.0 else 0.15) * area * alpha
              and m["outside"] == 0 and abs(m["top"] - 255 * alpha) <= 5
              and (r is None or (m["middle"] == 255) == filled)
              and (r is None or abs(m["corner"] - (255 * alpha if r == 0.0 else 0)) <= 5))
        if not ok:
            bad += 1
            report.failure("shapes", browser, "%s, %g px: light %.1f for %.1f, brightest %d, "
                           "outside its box %.1f, middle %d, corner %d" % (
                               name, asked, m["light"], area * alpha, m["top"], m["outside"],
                               m["middle"], m["corner"]))
    if not bad:
        report.line("shapes", browser, "outlines and lines from -1 to 50 px as thick and as bright as asked")


# textures_row in text_check.c: what each cell shows from the top, as bands of
# the texture (red, green, blue, yellow), and its tint.
BANDS = ((200, 40, 40), (40, 200, 40), (40, 40, 200), (200, 200, 40))
TEXTURE_CELLS = (
    ("upright", (0, 1, 2, 3), (255, 255, 255, 255)),
    ("flipped", (3, 2, 1, 0), (255, 255, 255, 255)),
    ("the middle half flipped", (2, 2, 1, 1), (255, 255, 255, 255)),
    ("flipped, tinted", (3, 2, 1, 0), (128, 255, 64, 255)),
    ("flipped, half see-through", (3, 2, 1, 0), (255, 255, 255, 128)),
    ("large, flipped", (3, 2, 1, 0), (255, 255, 255, 255)),
    ("large, flipped, tinted", (3, 2, 1, 0), (128, 255, 64, 255)),
)


def textures_row(report, browser, cells):
    bad = 0
    for (name, bands, tint), got in zip(TEXTURE_CELLS, cells):
        want = [[c * t / 255 * tint[3] / 255 for c, t in zip(BANDS[b], tint)] for b in bands]
        if any(abs(g - w) > 3 for gs, ws in zip(got, want) for g, w in zip(gs, ws)):
            bad += 1
            report.failure("shapes", browser, "texture %s: %s for %s" % (
                name, got, [[round(c) for c in b] for b in want]))
    if not bad:
        report.line("shapes", browser, "%d textures, upright and flipped, show their rows in order"
                    % len(TEXTURE_CELLS))


SET_NAMES = ("log", "ui", "mixed")


def accuracy_rows(report, browser, rows):
    for r in rows:
        where = "" if r["worst"] <= 0 else " (at %s line %d, unit %d)" % (
            SET_NAMES[r["set"]] if r["set"] < 3 else "?", r["line"], r["unit"])
        detail = "face %d %d px: worst %.4f px over %d unit ends%s" % (
            r["face"], r["size"], r["worst"], r["units"], where)
        if r["units"] == 0 or r["worst"] < 0:
            report.failure("accuracy", browser, detail + ": nothing was compared")
        elif r["short"]:
            report.failure("accuracy", browser, detail + ": %d runs not filled" % r["short"])
        else:
            report.line("accuracy", browser, detail, r["worst"])


def spacing_scenario(report, chrome):
    """Run on the accuracy page, which has the faces loaded."""
    for face in FACES:
        for spacing in (3, -1):
            worst = chrome.cdp.js("window.__wc.ex.check_spacing(%d, 14, %d)" % (face, spacing))
            if worst < 0:
                report.failure("spacing", "chrome", "face %d: the check could not measure" % face)
            else:
                report.line("spacing", "chrome", "face %d 14 px, spacing %d: worst %.4f px "
                            "from (n - 1) gaps" % (face, spacing, worst), worst)


def editor_scenarios(report, chrome, base_url, face):
    c = chrome.cdp
    chrome.open("%s?scenario=editor&face=%d" % (base_url, face))
    first = c.js("window.__wc.frames[0]")
    report.line("first-frame", "chrome", "face %d: %.1f ms, %.1f ms measuring, %d advances calls"
                % (face, first["d"], first["m"], first["c"].get("measure_text_advances", 0)))
    c.wait(1.0)
    c.click(EDITOR_X, EDITOR_Y)
    c.wait(0.5)

    mark = c.js("window.__wc.frames.length")
    for _ in range(PAGE_DOWNS):
        c.key("PageDown", 34)
        time.sleep(0.03)
    c.wait(0.8)
    frames = c.js("window.__wc.frames.slice(%d)" % mark)
    moves = [f for f in frames if f["c"].get("measure_text_advances", 0) >= PAGE_MOVE_RUNS]
    if not moves:
        report.failure("page-move", "chrome", "face %d: no frame brought a page into view "
                       "(%d frames)" % (face, len(frames)))
    else:
        ms = sorted(f["m"] for f in moves)
        report.line("page-move", "chrome",
                    "face %d: %d page moves, measuring median %.1f ms, max %.1f ms "
                    "(frame median %.1f ms)" % (face, len(moves), statistics.median(ms), ms[-1],
                                                statistics.median(f["d"] for f in moves)),
                    statistics.median(ms), bound="page-move-mono" if face == 1 else None)

    c.wait(0.5)
    mark = c.js("window.__wc.frames.length")
    c.wait(3.0)
    frames = c.js("window.__wc.frames.slice(%d)" % mark)
    crossings = [f["c"].get("measure_text_slice", 0) for f in frames]
    if not frames:
        report.failure("unchanged", "chrome", "face %d: no frame ran at rest (the caret "
                       "should blink)" % face)
    else:
        report.line("unchanged", "chrome",
                    "face %d: %d resting frames, measure crossings max %d, median %d"
                    % (face, len(frames), max(crossings), statistics.median(crossings)),
                    max(crossings))


def scale_scenario(report, chrome, base_url, face):
    widths = {}
    for scale in (1, 2):
        chrome.open("%s?scenario=accuracy&faces=%d" % (base_url, face), scale)
        ratio = chrome.cdp.js("window.devicePixelRatio")
        if ratio != scale:
            report.failure("scale", "chrome", "face %d: the page ran at pixel ratio %s, not %d"
                           % (face, ratio, scale))
            return
        for size in SIZES:
            widths[(scale, size)] = chrome.cdp.js(
                "(() => { const ex = window.__wc.ex; const p = ex.check_widths(%d, %d);"
                " return Array.from(new Float32Array(ex.memory.buffer, p, ex.check_units())); })()"
                % (face, size))
    chrome.open("%s?scenario=accuracy&faces=%d" % (base_url, face), 1)
    for size in SIZES:
        a, b = widths[(1, size)], widths[(2, size)]
        if not a or len(a) != len(b):
            report.failure("scale", "chrome", "face %d %d px: %d and %d widths measured"
                           % (face, size, len(a or []), len(b or [])))
            continue
        worst = max(abs(x - y) for x, y in zip(a, b))
        report.line("scale", "chrome", "face %d %d px: %d lines, worst difference %.4f px "
                    "between pixel ratios 1 and 2" % (face, size, len(a), worst), worst)


def fonts_scenario(report, chrome, base_url):
    c = chrome.cdp
    chrome.open("%s?scenario=fonts" % base_url)
    widths = c.js("[0, 1, 3].map((i) => window.__wc.ex.check_first_width(i))")
    report.line("startup", "chrome", "the first frame measured \"0\" at 14 px as %.3f px in "
                "JetBrains Mono, loaded in init (a cell is %.1f px)" % (widths[1], MONO_CELL),
                abs(widths[1] - MONO_CELL))

    # The late face: frames run back to back until LATE_FRAME, which asks
    # for it; the loop then rests until it arrives, LATE_DELAY later.
    c.wait_for("window.__wc.ex.check_frames() >= %d" % LATE_FRAME, 10, "frame %d" % LATE_FRAME)
    c.wait(0.8)
    env0, frames0 = c.js("[window.__wc.ex.check_text_env(), window.__wc.ex.check_frames()]")
    c.wait(0.6)
    frames_rest = c.js("window.__wc.ex.check_frames()")
    c.wait(LATE_DELAY + 1.0)
    env1, frames1 = c.js("[window.__wc.ex.check_text_env(), window.__wc.ex.check_frames()]")
    c.wait(2.0)
    frames2 = c.js("window.__wc.ex.check_frames()")
    detail = ("text environment %d -> %d; frames %d at rest, %d after the load, %d two "
              "seconds later" % (env0, env1, frames0, frames1, frames2))
    if frames_rest != frames0:
        report.failure("late-load", "chrome", detail + ": the loop was not resting before the load")
    elif env1 - env0 != 1 or frames1 <= frames0 or frames2 != frames1:
        report.failure("late-load", "chrome", detail)
    else:
        report.line("late-load", "chrome", detail + ": swapped once, woke, rested")

    failures = [m for m in c.console if "font load failed" in m]
    detail = ("%d console report(s) %s; its first-frame width %.3f px against the default "
              "face's %.3f px" % (len(failures), failures[:1], widths[2], widths[0]))
    if (len(failures) != 1 or "missing-font.ttf" not in failures[0]
            or abs(widths[2] - widths[0]) > 0.01):
        report.failure("failed-load", "chrome", detail)
    else:
        report.line("failed-load", "chrome", detail)


def startup_variant(report, chrome, base_url, scenario, what, press_copy):
    """The init face, held 1.5 s, must still be what the first frame measures
    when a frame is asked for before the hold ends."""
    c = chrome.cdp
    chrome.cdp.call("Emulation.setDeviceMetricsOverride", width=W, height=H,
                    deviceScaleFactor=1, mobile=False)
    c.console = []
    c.call("Page.navigate", url="%s?scenario=%s" % (base_url, scenario))
    # The host installs its listeners in the same task that runs init, so
    # once the module's exports are visible the keys reach the host.
    c.wait_for("window.__wc && window.__wc.ex", 30, "the module's init")
    held = c.js("window.__wc.frames.length") == 0
    if press_copy:
        for kind in ("keyDown", "keyUp"):
            c.call("Input.dispatchKeyEvent", type=kind, key="c", code="KeyC",
                   modifiers=2, windowsVirtualKeyCode=67, nativeVirtualKeyCode=67)
    c.wait_for("window.__wc.ready", 30, "the first frame")
    width = c.js("window.__wc.ex.check_first_width(1)")
    detail = ("%s: the first frame measured \"0\" at 14 px as %.3f px (a cell is %.1f px)"
              % (what, width, MONO_CELL))
    if press_copy and not held:
        report.failure("startup", "chrome", detail + ": a frame ran before the key was sent")
    else:
        report.line("startup", "chrome", detail, abs(width - MONO_CELL))


def zoom_scenario(report, chrome, base_url):
    """A browser zoom can change the pixel ratio and the CSS size together so
    that the canvas backing size stays the same: the transform must follow
    the ratio anyway."""
    c = chrome.cdp
    chrome.open("%s?scenario=accuracy&faces=0" % base_url, 1)
    transform = "document.getElementById('wlx-canvas').getContext('2d').getTransform().a"
    before = c.js(transform)
    frames = c.js("window.__wc.frames.length")
    c.call("Emulation.setDeviceMetricsOverride", width=1024, height=640,
           deviceScaleFactor=1.25, mobile=False)
    c.wait_for("window.__wc.frames.length > %d" % frames, 10, "a frame after the zoom")
    c.wait(0.2)
    ratio, after, backing = c.js(
        "[window.devicePixelRatio, %s, [document.getElementById('wlx-canvas').width,"
        " document.getElementById('wlx-canvas').height]]" % transform)
    detail = ("ratio 1 -> %s at a %dx%d canvas: transform scale %.3f -> %.3f"
              % (ratio, backing[0], backing[1], before, after))
    if ratio != 1.25 or backing != [W, H]:
        report.failure("zoom", "chrome", detail + ": the page did not take the zoom as set up")
    else:
        report.line("zoom", "chrome", detail, abs(after - ratio))


# The keys scenario's page side. A synthetic event reaches the host's listeners
# as a real one does, and tells whether they kept it from the browser.
KEYS_JS = r"""
(() => {
  const O = %s, K = %s;
  const log = [];
  window.__wc.keys = {
    log,
    // What a frame received, read after it: the check module's own input
    // (check_frame_input), or the host's block where a module has none.
    read(ex) {
      let p = ex.check_frame_input ? ex.check_frame_input() : ex.wlx_wasm_input_state;
      if (p instanceof WebAssembly.Global) p = p.value;
      const u8 = new Uint8Array(ex.memory.buffer);
      const on = (at) => Object.keys(K).filter((k) => u8[p + O[at] + K[k]]);
      let text = "";
      for (let i = p + O.text_input; u8[i]; i++) text += String.fromCharCode(u8[i]);
      log.push({ pressed: on("keys_pressed"), down: on("keys_down"),
                 mods: new Uint32Array(ex.memory.buffer)[(p + O.modifiers) >> 2], text });
    },
    // Sends a key press and no release; true: the host kept it from the browser.
    press: (code, key, ctrlKey, more) => !document.dispatchEvent(new KeyboardEvent("keydown",
      { code, key, ctrlKey, bubbles: true, cancelable: true, ...more })),
    release: (code, key, more) => document.dispatchEvent(new KeyboardEvent("keyup",
      { code, key, bubbles: true, cancelable: true, ...more })),
  };
  return true;
})()
"""


# --- helpers the browser scenarios share ----------------------------------------

_HOST_JS = None


def host_js():
    """The web host's source, read once."""
    global _HOST_JS
    if _HOST_JS is None:
        with open(os.path.join(ROOT, "web", "wollix_wasm.js"), encoding="utf-8") as f:
            _HOST_JS = f.read()
    return _HOST_JS


def install_keys(c, keys=None):
    """The page's key helpers (KEYS_JS), reading the input record at the
    host's INPUT_OFFSETS; keys are the WLX_KEY entries its log names."""
    c.js(KEYS_JS % (json.dumps(_host_object(host_js(), "INPUT_OFFSETS")), json.dumps(keys or {})))


def input_offset(field):
    """The byte offset of a WLX_Input_State field, from the host's table."""
    return _host_object(host_js(), "INPUT_OFFSETS")[field]


def checker(report, name):
    """A scenario's check: its line when ok, else its failure."""
    def check(ok, detail):
        (report.line if ok else report.failure)(name, "chrome", detail)
    return check


def key_code(ch):
    """The KeyboardEvent code of the key that types ch."""
    if ch == " ":
        return "Space"
    return "Digit" + ch if ch.isdigit() else "Key" + ch.upper()


def rect_of(c, selector):
    """An element's box in the page's viewport: [left, top, width, height]."""
    return c.js("(() => { const b = document.querySelector(%s).getBoundingClientRect();"
                " return [b.left, b.top, b.width, b.height]; })()" % json.dumps(selector))


def touch_tap(c, x, y):
    """A finger on (x, y) for 150 ms, then 400 ms of frames after it lifts."""
    c.call("Input.dispatchTouchEvent", type="touchStart", touchPoints=[{"x": x, "y": y}])
    c.wait(0.15)
    c.call("Input.dispatchTouchEvent", type="touchEnd", touchPoints=[])
    c.wait(0.4)


def wasm_text(c, export, win="window"):
    """The C string this export of the check module points at, in the window
    the expression win names (a frame's contentWindow, say)."""
    return c.js("(() => { const ex = %s.__wc.ex, u8 = new Uint8Array(ex.memory.buffer); let s = '';"
                " for (let p = ex.%s(); u8[p]; p++) s += String.fromCharCode(u8[p]);"
                " return s; })()" % (win, export))


def keys_scenario(report, chrome, base_url):
    c = chrome.cdp
    chrome.open("%s?scenario=editor" % base_url)
    keys = {k: v for k, v in _host_object(host_js(), "WLX_KEY").items() if k in ("F", "F3", "A", "G")}
    install_keys(c, keys)
    check = checker(report, "keys")

    def frames(expr):
        """Runs expr in the page within one task, then the frames it led to."""
        c.js("window.__wc.keys.log.length = 0")
        value = c.js("((k) => (%s))(window.__wc.keys)" % expr)
        c.wait(0.3)
        return value, c.js("window.__wc.keys.log")

    CTRL = 2
    chord = 'k.press("KeyF", "f", true)'
    blur = 'window.dispatchEvent(new Event("blur"))'

    def presses(log):
        return [(f["pressed"], f["mods"]) for f in log if f["pressed"]]

    _, first = frames("[%s, %s]" % (chord, blur))
    _, again = frames(chord)
    # The loop rests with the key held; the focus goes then.
    _, resting = frames(blur)
    # A press after the focus went and before any frame.
    frames(chord)
    _, at_once = frames("[%s, %s]" % (blur, chord))
    frames('k.release("KeyF", "f")')

    def let_go(log):
        return bool(log) and log[-1]["down"] == [] and log[-1]["mods"] == 0

    ok = (presses(first) == presses(again) == presses(at_once) == [(["F"], CTRL)]
          and let_go(first) and let_go(resting))
    detail = ("Ctrl+F whose release went elsewhere: read as %s, let go %s, after a rest %s; "
              "the next presses read as %s and %s"
              % (presses(first), let_go(first), let_go(resting), presses(again), presses(at_once)))
    check(ok, detail)

    # A Mac: no release is reported for a key let go while Cmd is held.
    CMD = 8
    cmd_f = 'k.press("KeyF", "f", false, { metaKey: true })'
    cmd_up = 'k.release("MetaLeft", "Meta")'
    plain_f = 'k.press("KeyF", "f", false)'
    frames('k.press("MetaLeft", "Meta", false, { metaKey: true })')
    chords = [presses(frames(cmd_f)[1]) for _ in range(3)]
    _, repeat = frames('k.press("KeyF", "f", false, { metaKey: true, repeat: true })')
    # The other Cmd key is still down.
    _, one_up = frames('k.release("MetaRight", "Meta", { metaKey: true })')
    _, up = frames(cmd_up)
    _, after = frames(plain_f)
    frames('k.release("KeyF", "f")')
    # The release of Cmd is missing as well.
    frames(cmd_f)
    _, unseen = frames(plain_f)
    # Without Cmd, a key stays down until its own release, and is pressed once.
    _, twice = frames(plain_f)
    _, other = frames('[k.press("KeyA", "A", false, { shiftKey: true }), k.release("KeyA", "a")]')
    frames('k.release("KeyF", "f")')
    ok = (chords == [[(["F"], CMD)]] * 3 and presses(repeat) == [] and one_up[-1]["down"] == ["F"]
          and let_go(up) and presses(after) == presses(unseen) == [(["F"], 0)]
          and presses(twice) == [] and other[-1]["down"] == ["F"])
    detail = ("Cmd+F three times with Cmd held and no release: read as %s, a repeat as %s; "
              "down with one Cmd key up %s, let go with both up %s; F alone then reads as %s and %s, "
              "still down as %s; down after Shift+A came and went %s"
              % (chords, presses(repeat), one_up[-1]["down"], let_go(up), presses(after), presses(unseen),
                 presses(twice), other[-1]["down"]))
    check(ok, detail)

    # No field has the focus. (code, key, Ctrl): whether the browser may act.
    want = [("Slash", "/", False, True), ("Quote", "'", False, True), ("KeyA", "a", False, True),
            ("Slash", "/", True, False), ("KeyF", "f", True, False), ("F3", "F3", False, False)]
    got, typed = [], ""
    for code, key, ctrl, _ in want:
        kept, seen = frames("k.press(%s, %s, %s)" % (json.dumps(code), json.dumps(key), json.dumps(ctrl)))
        frames("k.release(%s, %s)" % (json.dumps(code), json.dumps(key)))
        got.append(kept)
        typed += "".join(f["text"] for f in seen)
    ok = got == [w[3] for w in want] and typed == "/'a"
    detail = ("no field focused: kept from the browser %s; typed %r"
              % (" ".join("%s%s" % ("Ctrl+" if w[2] else "", w[1]) for w, g in zip(want, got) if g), typed))
    check(ok, detail)

    # Each press is read with the modifiers it was made with, whatever comes
    # before its frame. One list item is one task, so its events land before
    # one frame; separate items are separate frames.
    ctrl_d, ctrl_u = 'k.press("ControlLeft", "Control", true)', 'k.release("ControlLeft", "Control")'
    f_d = lambda ctrl: 'k.press("KeyF", "f", %s)' % ("true" if ctrl else "false")
    f_u = lambda ctrl: 'k.release("KeyF", "f", { ctrlKey: %s })' % ("true" if ctrl else "false")
    g_d, g_u = 'k.press("KeyG", "g", false)', 'k.release("KeyG", "g")'
    cases = {
        "slow": [[ctrl_d], [f_d(True)], [f_u(True)], [ctrl_u]],
        "fast": [[ctrl_d, f_d(True), f_u(True), ctrl_u]],
        "fast_tap": [[f_d(False), f_u(False)]],
        "ctrl_early": [[ctrl_d], [f_d(True), ctrl_u], [f_u(False)]],
        "mirror": [[f_d(False), ctrl_d], [f_u(True), ctrl_u]],
        "press_change_press": [[ctrl_d, f_d(True), f_u(True), ctrl_u, g_d, g_u]],
    }
    want = {"slow": [(["F"], CTRL)], "fast": [(["F"], CTRL)], "fast_tap": [(["F"], 0)],
            "ctrl_early": [(["F"], CTRL)], "mirror": [(["F"], 0)],
            "press_change_press": [(["F"], CTRL), (["G"], 0)]}
    read = {}
    for name, parts in cases.items():
        read[name] = []
        for part in parts:
            read[name] += presses(frames("[%s]" % ", ".join(part))[1])
    ok = read == want
    detail = "presses and the modifiers they were made with: %s" % "; ".join(
        "%s %s" % (n, read[n]) for n in cases)
    check(ok, detail)

    order_rows(report, chrome, base_url)


def order_rows(report, chrome, base_url):
    """Presses inside one frame are applied in the order they were made: a
    press that types no text has a frame of its own, with no text, presses
    that type text share one, and no key is pressed twice in one. Each row is
    read once a task per press, so a frame runs between them, and once inside
    one task, and the two must agree."""
    c = chrome.cdp
    all_keys = _host_object(host_js(), "WLX_KEY")
    check = checker(report, "keys")

    def key(t, target, code, k, shift=False, ctrl=False):
        return ("%s.dispatchEvent(new KeyboardEvent('%s',{code:'%s',key:'%s',shiftKey:%s,ctrlKey:%s,"
                "bubbles:true,cancelable:true}))" % (target, t, code, k, "true" if shift else "false",
                                                     "true" if ctrl else "false"))

    def tap(target, code, k, **m):
        return [key("keydown", target, code, k, **m), key("keyup", target, code, k, **m)]

    def typed(target, ch, proxy, code=None):
        if code is None:
            code = key_code(ch)
        steps = [key("keydown", target, code, ch)]
        if proxy:   # the text proxy's input event follows its keydown
            steps.append("%s.dispatchEvent(new InputEvent('input',{inputType:'insertText',data:'%s',"
                         "bubbles:true}))" % (target, ch))
        return steps + [key("keyup", target, code, ch)]

    def run(groups, each):
        c.js("window.__wc.keys.log.length = 0")
        if each:
            for g in groups:
                c.js("[%s]" % ", ".join(g))
                c.wait(0.15)
        else:
            c.js("[%s]" % ", ".join(sum(groups, [])))
        c.wait(0.4)
        return c.js("window.__wc.keys.log")

    # The canvas path: no field has the focus, so the host collects a key's
    # text in its keydown, in the module's key queue after the key's press.
    chrome.open("%s?scenario=editor" % base_url)
    install_keys(c, all_keys)
    c.wait(0.3)
    doc = "document"
    groups = [typed(doc, "a", False), typed(doc, "b", False), tap(doc, "ArrowLeft", "ArrowLeft"),
              typed(doc, "c", False)]
    frames = [(f["pressed"], f["text"]) for f in run(groups, False) if f["pressed"] or f["text"]]
    # A key pressed twice: its second press starts the next frame.
    again = [typed(doc, "a", False), typed(doc, "a", False), typed(doc, "b", False)]
    twice = [(f["pressed"], f["text"]) for f in run(again, False) if f["pressed"] or f["text"]]
    # A comma (a key with no Wollix code) after Left: its text has the next
    # frame, with no press.
    comma = [tap(doc, "ArrowLeft", "ArrowLeft"), typed(doc, ",", False, "Comma")]
    after = [(f["pressed"], f["text"]) for f in run(comma, False) if f["pressed"] or f["text"]]
    ok = (frames == [(["A", "B"], "ab"), (["LEFT"], ""), (["C"], "c")]
          and twice == [(["A"], "a"), (["A", "B"], "ab")]
          and after == [(["LEFT"], ""), ([], ",")])
    check(ok, "inside one task, no field focused: a, b, Left, c reads as frames %s; "
        "a, a, b as %s; Left, comma as %s" % (frames, twice, after))

    # The text proxy's path, through a field: the clipboard scenario's first
    # row ("field text"), the caret at its end.
    tgt = "document.activeElement"
    shift_left = ([key("keydown", tgt, "ShiftLeft", "Shift", shift=True)]
                  + tap(tgt, "ArrowLeft", "ArrowLeft", shift=True) + [key("keyup", tgt, "ShiftLeft", "Shift")])
    ctrl_a = [key("keydown", tgt, "ControlLeft", "Control", ctrl=True)] + tap(tgt, "KeyA", "a", ctrl=True)
    ctrl_x = tap(tgt, "KeyX", "x", ctrl=True) + [key("keyup", tgt, "ControlLeft", "Control")]
    bs, left, home = tap(tgt, "Backspace", "Backspace"), tap(tgt, "ArrowLeft", "ArrowLeft"), tap(tgt, "Home", "Home")
    t = lambda ch: typed(tgt, ch, True)
    comma, dot = typed(tgt, ",", True, "Comma"), typed(tgt, ".", True, "Period")
    rows = [
        ("Shift+Left, Backspace, x", [shift_left, bs, t("x")], "field texx"),
        ("a, b, Left, c", [t("a"), t("b"), left, t("c")], "field textacb"),
        ("Backspace, x, y", [bs, t("x"), t("y")], "field texxy"),
        ("Ctrl+A, Ctrl+X", [ctrl_a, ctrl_x], ""),
        ("x, Backspace", [t("x"), bs], "field text"),
        ("a, Home, b", [t("a"), home, t("b")], "bfield texta"),
        ("Backspace three times", [bs, bs, bs], "field t"),
        ("Backspace, comma", [bs, comma], "field tex,"),
        ("Left, period", [left, dot], "field tex.t"),
        ("Backspace, comma, x", [bs, comma, t("x")], "field tex,x"),
        ("comma, Ctrl+A, x", [comma, ctrl_a, [key("keyup", tgt, "ControlLeft", "Control")], t("x")], "x"),
    ]

    def edit(groups, each):
        chrome.open("%s?scenario=clipboard" % base_url)
        install_keys(c, all_keys)
        c.wait(0.3)
        c.click(W / 2, 20)
        c.wait(0.3)
        if c.js("document.activeElement.tagName") != "TEXTAREA":
            return None, []
        c.js("[%s]" % ", ".join(tap(tgt, "End", "End")))
        c.wait(0.3)
        log = run(groups, each)
        return wasm_text(c, "check_clip_text"), log

    read = []
    for name, groups, want_text in rows:
        slow, fast = edit(groups, True)[0], edit(groups, False)[0]
        read.append((name, slow, fast, slow == fast == want_text))
    ok = all(r[3] for r in read)
    detail = "the same edit a press per frame and inside one frame: %s" % "; ".join(
        "%s %r/%r" % (n, a, b) for n, a, b, _ in read)
    check(ok, detail)

    # Ten Backspaces inside one task: none is folded into another.
    text, log = edit([bs] * 10, False)
    erased = sum(1 for f in log if "BACKSPACE" in f["pressed"])
    ok = text == "" and erased == 10
    check(ok, "ten Backspaces inside one task: %d frames read one, the field %r" % (erased, text))


def shortcuts_scenario(report, chrome, base_url):
    """A module that names F, F3 and A in init. The page's events are synthetic,
    as in the keys scenario, except the text typed into the field: headless
    Chrome has no find bar, so what a bar would take cannot be seen here."""
    c = chrome.cdp
    ex = "window.__wc.ex"
    agent, own_platform = c.js("[navigator.userAgent, navigator.platform]")

    def open_on(platform):
        """The scenario's page in a browser that names this platform."""
        c.call("Emulation.setUserAgentOverride", userAgent=agent, platform=platform)
        chrome.open("%s?scenario=shortcuts" % base_url)
        install_keys(c)

    def press(code, key, mods="", repeat=False):
        """Whether the host kept this press from the browser."""
        more = {m + "Key": m in mods.split() for m in ("ctrl", "shift", "alt", "meta")}
        more["repeat"] = repeat
        kept = c.js("window.__wc.keys.press(%s, %s, false, %s)"
                    % (json.dumps(code), json.dumps(key), json.dumps(more)))
        c.wait(0.1)
        return kept

    def tap(code, key, mods=""):
        kept = press(code, key, mods)
        c.js("window.__wc.keys.release(%s, %s)" % (json.dumps(code), json.dumps(key)))
        c.wait(0.1)
        return kept

    def field():
        return wasm_text(c, "check_find_text")

    def type_text(text):
        for ch in text:
            code = key_code(ch)
            c.call("Input.dispatchKeyEvent", type="keyDown", key=ch, text=ch, code=code,
                   windowsVirtualKeyCode=ord(ch.upper()))
            c.call("Input.dispatchKeyEvent", type="keyUp", key=ch, code=code,
                   windowsVirtualKeyCode=ord(ch.upper()))
        c.wait(0.3)

    def combinations():
        """F with every combination of modifiers, the field focused: the ones
        the host keeps, and those where it and the application differ. A letter
        is kept exactly when the application reads it as a shortcut."""
        kept_with, differ = [], []
        for n in range(16):
            mods = " ".join(m for i, m in enumerate(("ctrl", "shift", "alt", "meta")) if n >> i & 1)
            before = c.js("%s.check_find_presses()" % ex)
            kept = tap("KeyF", "f", mods)
            read = c.js("%s.check_find_presses()" % ex) > before
            if kept:
                kept_with.append(mods)
            if kept != read:
                differ.append("%s+F kept %s, read as a shortcut %s" % (mods or "plain", kept, read))
        return kept_with, differ

    def copied_with(mod):
        """What the browser's copy event is given after select all and copy."""
        more = json.dumps({mod + "Key": True})
        c.js("window.__wc.keys.press('KeyA', 'a', false, %s)" % more)
        c.wait(0.1)
        return c.js("(() => { window.__wc.keys.press('KeyC', 'c', false, %s); const d = new DataTransfer();"
                    " document.dispatchEvent(new ClipboardEvent('copy', { clipboardData: d, cancelable: true }));"
                    " return d.getData('text'); })()" % more)

    check = checker(report, "shortcuts")

    open_on("Linux x86_64")
    answers = c.js("%s.check_kept()" % ex)
    warned = len([t for t in c.console if "cannot be kept" in t])
    check(answers == 0b0000111 and warned == 4,
          "init named F F3 A, then C X V and no key: the host's answers %s, %d lines on the console"
          % (format(answers, "07b")[::-1], warned))

    # Ctrl+F focuses the field, a held key repeats, and the next keys are typed.
    first = press("KeyF", "f", "ctrl")
    repeats = [press("KeyF", "f", "ctrl", repeat=True) for _ in range(3)]
    c.js("window.__wc.keys.release('KeyF', 'f')")
    c.wait(0.2)
    type_text("fa3")
    text = field()
    check(first and all(repeats) and text == "fa3",
          "Ctrl+F kept %s, its repeats %s; the field then holds %r" % (first, all(repeats), text))

    kept_with, differ = combinations()
    check(not differ and kept_with == ["ctrl", "ctrl shift", "ctrl meta", "ctrl shift meta"],
          "F with 16 combinations of modifiers: %s"
          % ("; ".join(differ) or "kept exactly when wlx_mod_command_down is true (%s)" % ", ".join(kept_with)))

    # (code, key, modifiers): whether the host keeps it.
    want = [("F3", "F3", "", True), ("F3", "F3", "shift", True), ("F3", "F3", "ctrl", True),
            ("F3", "F3", "alt", False), ("F5", "F5", "", False), ("KeyG", "g", "ctrl", False),
            ("KeyC", "c", "ctrl", False), ("KeyX", "x", "ctrl", False), ("KeyV", "v", "ctrl", False)]
    got = [tap(code, key, mods) for code, key, mods, _ in want]
    late = [c.js("%s.check_keep_shortcut(%d)" % (ex, _host_object(host_js(), "WLX_KEY")["G"])), tap("KeyG", "g", "ctrl")]
    check(got == [w[3] for w in want] and late == [1, True],
          "kept: %s; Ctrl+G once it is named: %s"
          % (" ".join((w[2] + "+" if w[2] else "") + w[1] for w, g in zip(want, got) if g), late[1]))

    # The browser's copy event gets the selection, with A named as well.
    copied = copied_with("ctrl")
    check(copied == field() != "", "Ctrl+A, Ctrl+C: the browser's copy event is given %r" % copied)

    # A Mac. Select all and copy with Ctrl read nothing there.
    open_on("MacIntel")
    first = tap("KeyF", "f", "meta")
    type_text("fa3")
    text = field()
    with_ctrl = copied_with("ctrl")
    kept_with, differ = combinations()
    copied = copied_with("meta")
    check(first and text == "fa3" and with_ctrl == "" and copied == "fa3",
          "on a Mac: Cmd+F kept %s, the field then holds %r; the copy event is given %r after "
          "Cmd+A, Cmd+C and %r with Ctrl" % (first, text, copied, with_ctrl))
    check(not differ and len(kept_with) == 8 and all("meta" in m for m in kept_with),
          "on a Mac, F with 16 combinations: %s"
          % ("; ".join(differ) or "kept exactly when wlx_mod_command_down is true (%s)" % ", ".join(kept_with)))
    c.call("Emulation.setUserAgentOverride", userAgent=agent, platform=own_platform)


def clipboard_scenario(report, chrome, base_url):
    """The page's events are synthetic, as in the keys scenario. One that the
    host does not answer is left to the browser: None here."""
    c = chrome.cdp
    chrome.open("%s?scenario=clipboard" % base_url)
    install_keys(c)
    FIELD, PASSWORD, BUTTON = 20, 60, 100       # the rows' middles

    def click(y):
        c.click(W / 2, y)
        c.wait(0.2)

    c.js("""window.__wc.keys.clipboard = (kind, text) => {
               const d = new DataTransfer();
               if (text) d.setData("text/plain", text);
               const e = new ClipboardEvent(kind, { clipboardData: d, cancelable: true });
               return document.dispatchEvent(e) ? null : d.getData("text/plain");
             }""")

    def event(kind):
        """What the browser is given for a clipboard event without a key."""
        return c.js("window.__wc.keys.clipboard(%s)" % json.dumps(kind))

    def chord(key, then=None, text=""):
        """What the browser is given for Ctrl and a key and the clipboard event
        it sends with it: one task, so no frame of the loop runs between."""
        code = key_code(key) if len(key) == 1 else key
        given = c.js("((k) => { k.press(%s, %s, true); return %s; })(window.__wc.keys)"
                     % (json.dumps(code), json.dumps(key),
                        "k.clipboard(%s, %s)" % (json.dumps(then), json.dumps(text)) if then else "null"))
        c.wait(0.1)
        c.js("window.__wc.keys.release(%s, %s)" % (json.dumps(code), json.dumps(key)))
        c.wait(0.1)
        return given

    check = checker(report, "clipboard")

    # The application's own button, before any key and after one: the host has a
    # text then.
    click(BUTTON)
    button = [event("copy"), chord("c", "copy")]
    click(BUTTON)
    button.append(event("copy"))
    click(FIELD)
    chord("v")
    pasted = wasm_text(c, "check_clip_text")
    check(button == [None] * 3 and "from the button" in pasted,
          "copied by the application's button: the copy event without a key is given %r, after Ctrl+C with "
          "no field focused %r, for the button again %r; pasted into the field, which then holds %r"
          % (*button, pasted))

    chord("a")
    copied, again = chord("c", "copy"), event("copy")
    # A copy the browser sent no event for, then another key.
    chord("c")
    chord("Insert")
    later = event("copy")
    check(copied == pasted and again is None and later is None,
          "Ctrl+C with a selection: the copy event is given %r, a second one %r, one after another key %r"
          % (copied, again, later))

    chord("End")
    nothing = [chord("c", "copy"), chord("x", "cut")]
    click(PASSWORD)
    chord("a")
    password = [chord("c", "copy"), chord("x", "cut")]
    # It was selected whole if a paste replaces it.
    chord("v", "paste", "another")
    replaced = wasm_text(c, "check_clip_password")
    check(nothing == password == [None, None] and replaced == "another",
          "Ctrl+C and Ctrl+X after it: with nothing selected given %r and %r, with a password selected %r and %r; "
          "a paste over that selection leaves %r" % (*nothing, *password, replaced))

    # Text from another application.
    click(FIELD)
    chord("a")
    chord("v", "paste", "pasted here")
    pasted, after_paste = wasm_text(c, "check_clip_text"), [event("copy"), chord("c", "copy")]
    chord("a")
    cut, left = chord("x", "cut"), wasm_text(c, "check_clip_text")
    chord("v")
    back = wasm_text(c, "check_clip_text")
    check(pasted == cut == back == "pasted here" and after_paste == [None, None] and left == "",
          "a paste puts %r into the field; a copy event without a key is then given %r, Ctrl+C with nothing "
          "selected %r; Ctrl+X with a selection is given %r and leaves %r, and Ctrl+V brings back %r"
          % (pasted, *after_paste, cut, left, back))

    # Select-all and copy inside one task: the copy event is given the whole
    # field, so the frames of both presses ran inside the copy's key event.
    chord("End")
    both = c.js("((k) => { k.press('KeyA', 'a', true); k.press('KeyC', 'c', true);"
                " return k.clipboard('copy', ''); })(window.__wc.keys)")
    c.wait(0.1)
    c.js("window.__wc.keys.release('KeyC', 'c'); window.__wc.keys.release('KeyA', 'a')")
    c.wait(0.1)
    check(both == "pasted here",
          "Ctrl+A then Ctrl+C inside one task: the copy event is given %r" % both)


SHARED_ROW = (26, 68, 110, 152)    # the middles of check_shared rows 1-4 (8 px padding, 36 + 6)
SHARED_PANEL = (320, 284)          # inside check_shared's scroll panel (y 176-392 of a 400 px frame)
SHARED_EMPTY = (3, 100)            # canvas left of the rows, in the padding: nothing there scrolls
TOUCH_PANS = ("pan-x pan-y pinch-zoom", "manipulation")   # one value, two spellings


def shared_steps(report, chrome, base_url):
    """The steps the shared-page scenario's parts take: a page opened, keys and
    Tab, where the focus is, the wheel and the page's scroll, touch. F names
    the window holding the module in framed.html, MOD the page's own in
    beside.html."""
    c = chrome.cdp
    root = base_url.rsplit("/", 1)[0]
    check = checker(report, "shared")

    def open_page(path, inner):
        c.console = []
        c.call("Page.navigate", url="%s/%s" % (root, path))
        c.wait_for("(() => { try { const w = %s; return !!(w.__wc && w.__wc.ready); }"
                   " catch (e) { return false; } })()" % inner, 60, "the shared page's first frame")
        c.wait(0.3)

    def press(key, code, vk, shift=False, text=None):
        mods = 8 if shift else 0
        if shift:
            c.call("Input.dispatchKeyEvent", type="rawKeyDown", key="Shift", code="ShiftLeft",
                   windowsVirtualKeyCode=16, modifiers=8)
        down = dict(type="keyDown", key=key, code=code, windowsVirtualKeyCode=vk,
                    nativeVirtualKeyCode=vk, modifiers=mods)
        if text:
            down["text"] = text
        c.call("Input.dispatchKeyEvent", **down)
        c.call("Input.dispatchKeyEvent", type="keyUp", key=key, code=code,
               windowsVirtualKeyCode=vk, nativeVirtualKeyCode=vk, modifiers=mods)
        if shift:
            c.call("Input.dispatchKeyEvent", type="keyUp", key="Shift", code="ShiftLeft",
                   windowsVirtualKeyCode=16)
        c.wait(0.3)

    def tab(shift=False):
        press("Tab", "Tab", 9, shift)

    def type_text(text):
        for ch in text:
            press(ch, key_code(ch), ord(ch.upper()), text=ch)

    def at(inner):
        """Where the focus is: the page's active element, the module window's,
        whether that window's document has the focus, the focused row, and the
        keyboard_away byte the host wrote for the last frame."""
        return c.js("""(() => { const name = (el) => !el ? null : (el.id || el.tagName.toLowerCase());
            const w = %s, ex = w.__wc.ex;
            return { page: name(document.activeElement), inner: name(w.document.activeElement),
                     innerFocus: w.document.hasFocus(), row: ex.check_shared_focus(),
                     away: new Uint8Array(ex.memory.buffer)[ex.wlx_wasm_input_state.value + %d] };
            })()""" % (inner, input_offset("keyboard_away")))

    def click_row(frame_sel, row):
        r = rect_of(c, frame_sel)
        c.click(r[0] + 100, r[1] + SHARED_ROW[row - 1])
        c.wait(0.3)

    def focus(element_id):
        c.js("document.getElementById(%s).focus()" % json.dumps(element_id))
        c.wait(0.2)

    F = "document.getElementById('frame').contentWindow"
    MOD = "window"
    first = lambda w: wasm_text(c, "check_shared_first", w)
    last = lambda w: wasm_text(c, "check_shared_last", w)

    def frame_point(x, y):
        r = rect_of(c, "#frame")
        return r[0] + x, r[1] + y

    def wheel(at_xy, dy):
        x, y = frame_point(*at_xy)
        c.call("Input.dispatchMouseEvent", type="mouseMoved", x=x, y=y)
        c.wait(0.3)             # the move's frame says what a wheel there would do
        c.call("Input.dispatchMouseEvent", type="mouseWheel", x=x, y=y, deltaX=0, deltaY=dy)
        c.wait(0.6)
        return scrolled()

    def scrolled():
        return c.js("(() => { const ex = %s.__wc.ex; return { panel: ex.check_shared_scroll(),"
                    " end: ex.check_shared_scroll_max(), page: window.scrollY }; })()" % F)

    def page_to(y):
        c.js("(() => { window.scrollTo(0, %d); return window.scrollY; })()" % y)
        c.wait(0.3)

    touch_action = lambda w: c.js("%s.getComputedStyle(%s.document.getElementById('wlx-canvas')).touchAction"
                                  % (w, w))
    clicks = lambda w: c.js("%s.__wc.ex.check_shared_clicks()" % w)

    def tap(frame_sel, x, y):
        b = rect_of(c, frame_sel)
        touch_tap(c, b[0] + x, b[1] + y)

    def swipe(frame_sel, x, y, dy):
        """A finger that rests, so a frame sees the press, then moves 5 px a
        step: the browser takes the swipe while the finger is still within a
        row of where it started (Chrome's touch slop is 15-30 px)."""
        b = rect_of(c, frame_sel)
        x, y = b[0] + x, b[1] + y
        c.call("Input.dispatchTouchEvent", type="touchStart", touchPoints=[{"x": x, "y": y}])
        c.wait(0.1)
        steps = int(abs(dy) / 5)
        for i in range(1, steps + 1):
            c.call("Input.dispatchTouchEvent", type="touchMove",
                   touchPoints=[{"x": x, "y": y + dy * i / steps}])
            time.sleep(0.016)
        c.call("Input.dispatchTouchEvent", type="touchEnd", touchPoints=[])
        c.wait(0.6)
    return types.SimpleNamespace(c=c, check=check, open_page=open_page, press=press, tab=tab,
                                 type_text=type_text, at=at, click_row=click_row, focus=focus, F=F,
                                 MOD=MOD, first=first, last=last, frame_point=frame_point,
                                 wheel=wheel, scrolled=scrolled, page_to=page_to,
                                 touch_action=touch_action, clicks=clicks, tap=tap, swipe=swipe)


def shared_tab(s):
    """In a frame: Tab in and out both ways, an HTML field beside a focused
    Wollix field, a click bringing the keyboard back, buttons only, a context
    bound again, and a frame that keeps Tab."""
    c, check, open_page, tab, type_text, at = s.c, s.check, s.open_page, s.tab, s.type_text, s.at
    click_row, focus, F, first, last = s.click_row, s.focus, s.F, s.first, s.last

    # ---- In a frame: Tab in and out, both ways, from the fields at the ends.
    open_page("framed.html", F)
    focus("html_field")
    tab()
    came_in = at(F)
    type_text("ab")
    typed = first(F)
    tab(shift=True)
    out_back = at(F)
    check(came_in["page"] == "frame" and came_in["row"] == 1 and came_in["inner"] == "textarea"
          and typed == "ab" and out_back["page"] == "html_field" and out_back["row"] == 0
          and out_back["away"] == 1,
          "framed: Tab from the page's field lands on the first row, a field (%s), which takes "
          "\"ab\" (%r); Shift+Tab from it leaves to the page's field (%s)" % (came_in, typed, out_back))

    tab()
    rows = [at(F)["row"]]
    for _ in range(3):
        tab()
        rows.append(at(F)["row"])
    tab()
    out_fwd = at(F)
    tab(shift=True)
    back_in = at(F)
    check(rows == [1, 2, 3, 4] and out_fwd["page"] == "after" and out_fwd["away"] == 1
          and back_in["page"] == "frame" and back_in["row"] == 4,
          "framed: Tab walks rows %s, then leaves from the last field to the page's button after "
          "the frame (%s); Shift+Tab from there comes back to the last row (%s)" % (rows, out_fwd, back_in))

    # Two Tabs inside one frame from the third row: the second must read the
    # claims after the first moved to the last row, and leave. The frame's
    # animation frames are held while they are sent, so none falls between.
    tab(shift=True)
    on_three = at(F)
    c.js("(() => { const w = %s; w.__heldRaf = []; w.__raf = w.requestAnimationFrame;"
         " w.requestAnimationFrame = (cb) => { w.__heldRaf.push(cb); return 0; }; })()" % F)
    for _ in range(2):
        for kind in ("keyDown", "keyUp"):
            c.call("Input.dispatchKeyEvent", type=kind, key="Tab", code="Tab",
                   windowsVirtualKeyCode=9, nativeVirtualKeyCode=9)
    c.js("(() => { const w = %s; w.requestAnimationFrame = w.__raf;"
         " for (const cb of w.__heldRaf) w.__raf(cb); })()" % F)
    c.wait(0.3)
    twice = at(F)
    check(on_three["row"] == 3 and twice["page"] == "after" and twice["away"] == 1,
          "framed: two Tabs inside one frame from the third row (%s): the second reads the claims "
          "after the first and leaves to the page's button (%s)" % (on_three, twice))

    # ---- An HTML field beside a focused Wollix field.
    focus("html_field")
    type_text("xyz")
    c.wait(1.0)                 # many frames: none may take the focus back
    beside = c.js("document.getElementById('html_field').value")
    after_typing = at(F)
    check(beside == "xyz" and after_typing["page"] == "html_field" and after_typing["away"] == 1
          and last(F) == "",
          "framed: with the last Wollix field focused, the page's field takes \"xyz\" (%r) and keeps "
          "the focus over a second of frames (%s); the Wollix field got nothing (%r)"
          % (beside, after_typing, last(F)))

    # ---- A click brings the keyboard back.
    click_row("#frame", 1)
    type_text("c")
    clicked = at(F)
    check(clicked["row"] == 1 and clicked["away"] == 0 and first(F) == "abc",
          "framed: a click on the first field brings the keyboard back: it holds %r (%s)"
          % (first(F), clicked))

    # ---- Buttons only: leaving from the canvas itself, both ways.
    open_page("framed.html?face=1", F)
    focus("html_field")
    tab()
    b_in = at(F)
    tab(); tab()
    b_last = at(F)
    tab()
    b_out = at(F)
    focus("after")
    tab(shift=True)
    b_back = at(F)
    tab(shift=True); tab(shift=True)
    tab(shift=True)
    b_out_back = at(F)
    check(b_in["row"] == 1 and b_last["row"] == 3 and b_out["page"] == "after"
          and b_back["row"] == 3 and b_out_back["page"] == "html_field",
          "framed, buttons only: in on the first (%s), the third is the last (%s), Tab leaves from it (%s); "
          "Shift+Tab comes back on it (%s) and leaves past the first (%s)"
          % (b_in, b_last, b_out, b_back, b_out_back))

    # ---- A context bound again puts the host back on the zero claims: with
    # no frame in between, the next Tab is the page's.
    click_row("#frame", 1)
    clicked_in = at(F)
    c.js("%s.__wc.ex.check_shared_rebind()" % F)
    tab()
    rebound = at(F)
    check(clicked_in["page"] == "frame" and clicked_in["away"] == 0 and rebound["page"] == "after",
          "framed: after a click in the frame (%s), binding the context again leaves nothing claimed, "
          "so Tab goes to the page (%s)" % (clicked_in, rebound))

    # ---- data-wlx-page="whole": the frame keeps Tab, as it always did.
    open_page("framed.html?page=whole", F)
    click_row("#frame", 2)
    for _ in range(6):
        tab()
    whole = at(F)
    check(whole["page"] == "frame" and whole["innerFocus"] and whole["away"] == 0,
          "framed, data-wlx-page=\"whole\": six Tabs after a click stay in the frame (%s)" % whole)


def shared_wheel(s):
    """The wheel in a frame: Wollix's only where something would move."""
    c, check, open_page, F, frame_point = s.c, s.check, s.open_page, s.F, s.frame_point
    wheel, scrolled, page_to = s.wheel, s.scrolled, s.page_to

    # ---- The wheel in a frame: Wollix's only where something would move.
    open_page("framed.html", F)

    # A trackpad gesture that starts over the gap above the list: the browser
    # gives the whole scroll to the page (only its first wheel event can be
    # cancelled), so the list must not move when the page brings it under the
    # pointer.
    x, y = frame_point(320, 172)            # the gap between the rows and the list
    c.call("Input.dispatchMouseEvent", type="mouseMoved", x=x, y=y)
    c.wait(0.3)
    c.call("Input.synthesizeScrollGesture", x=x, y=y, xDistance=0, yDistance=-600,
           gestureSourceType="mouse", speed=600, preventFling=True)
    c.wait(0.8)
    gesture = scrolled()
    check(gesture["page"] > 300 and gesture["panel"] == 0,
          "framed: a scroll gesture that starts over the gap above the list scrolls the page alone, though "
          "the page brings the list under the pointer (%s)" % gesture)
    page_to(0)

    # The page moves the list under a still pointer: the wheel's own position
    # moves the pointer, so the claims follow it from the next wheel on.
    x, y = frame_point(320, 172)            # the gap between the rows and the list
    c.call("Input.dispatchMouseEvent", type="mouseMoved", x=x, y=y)
    c.wait(0.3)
    under = []
    for _ in range(3):
        c.call("Input.dispatchMouseEvent", type="mouseWheel", x=x, y=y, deltaX=0, deltaY=100)
        c.wait(0.4)
        under.append(scrolled())
    back = wheel(SHARED_PANEL, -100 * 60)
    check(under[0]["page"] > 0 and under[0]["panel"] == 0 and under[-1]["panel"] > 0
          and back["panel"] == 0 and back["page"] == under[-1]["page"],
          "framed: a wheel over the gap above the list scrolls the page, which moves the list under the "
          "pointer; the list takes the wheel from then on (%s); up over it scrolls it back to its top and "
          "not the page (%s)" % (under, back))
    page_to(0)

    empty = wheel(SHARED_EMPTY, 100)
    page_to(120)
    top = wheel(SHARED_PANEL, -100)
    page_to(0)
    into = wheel(SHARED_PANEL, 100)
    middle = wheel(SHARED_PANEL, 100)
    to_end = wheel(SHARED_PANEL, 100 * 60)
    past_end = wheel(SHARED_PANEL, 100)
    check(empty["page"] > 0 and empty["panel"] == 0
          and top["page"] < 120 and top["panel"] == 0
          and 0 < into["panel"] < middle["panel"] < into["end"] and middle["page"] == 0
          and to_end["panel"] == to_end["end"] and to_end["page"] == 0
          and past_end["page"] > 0 and past_end["panel"] == past_end["end"],
          "framed: the wheel over empty canvas scrolls the page (%s); up over the list at its top "
          "scrolls the page (%s, from 120); down over the list scrolls the list and not the page, from "
          "its top (%s) and from its middle (%s), to its end (%s); down at its end scrolls the page (%s)"
          % (empty, top, into, middle, to_end, past_end))


def shared_touch(s):
    """Touch in a frame: the page pans until a tap. On the framed page the
    wheel part opened."""
    c, check, at, click_row, focus, F = s.c, s.check, s.at, s.click_row, s.focus, s.F
    frame_point, page_to, touch_action, clicks = s.frame_point, s.page_to, s.touch_action, s.clicks
    tap, swipe = s.tap, s.swipe

    # ---- Touch in a frame: the page pans until a tap.
    page_to(0)
    c.call("Emulation.setTouchEmulationEnabled", enabled=True, maxTouchPoints=1)

    # The canvas has the keyboard (a mouse click on a button), touch is not
    # engaged: a swipe from the first field presses nothing, so the field
    # does not take the focus.
    click_row("#frame", 2)
    before = touch_action(F)
    swipe("#frame", 100, SHARED_ROW[0] + 14, -150)
    field_swipe = at(F)
    page_to(0)
    clicks_before = clicks(F)
    swipe("#frame", 100, SHARED_ROW[1] + 14, -150)    # from low on the button, upward
    swiped = {"touch": touch_action(F), "clicks": clicks(F) - clicks_before, "page": c.js("window.scrollY")}
    page_to(0)
    tap("#frame", 100, SHARED_ROW[1])
    tapped = {"touch": touch_action(F), "clicks": clicks(F) - clicks_before}
    focus("after")
    left = touch_action(F)
    c.call("Emulation.setTouchEmulationEnabled", enabled=False)
    # A pen taps too; a mouse click engages nothing.
    x, y = frame_point(100, SHARED_ROW[2])
    for kind in ("mouse", "pen"):
        for event in ("mousePressed", "mouseReleased"):
            c.call("Input.dispatchMouseEvent", type=event, x=x, y=y, button="left", clickCount=1,
                   pointerType=kind)
            c.wait(0.15)
        if kind == "mouse":
            by_mouse = touch_action(F)
    by_pen = touch_action(F)
    focus("after")
    check(before in TOUCH_PANS and field_swipe["row"] == 0 and field_swipe["inner"] == "wlx-canvas"
          and swiped["touch"] in TOUCH_PANS and swiped["clicks"] == 0
          and tapped["touch"] == "none" and tapped["clicks"] == 1 and left in TOUCH_PANS
          and by_mouse in TOUCH_PANS and by_pen == "none",
          "framed: after a mouse click the canvas keeps the page's panning (%r); a swipe from the first "
          "field leaves it unfocused (%s); a swipe from a button moves the page and is no click (%s); a tap "
          "on the button clicks it and engages the canvas (%s); the keyboard leaving gives the page its "
          "panning back (%r); a mouse click then leaves it (%r), a pen tap engages it (%r)"
          % (before, field_swipe, swiped, tapped, left, by_mouse, by_pen))


def shared_beside(s):
    """Beside HTML in one page: a canvas focused before the module loaded, a
    focus that comes late, a field of the page beside, Ctrl+wheel, and a tap
    elsewhere in the page."""
    c, check, open_page, press, tab = s.c, s.check, s.open_page, s.press, s.tab
    type_text, at, click_row, focus, MOD = s.type_text, s.at, s.click_row, s.focus, s.MOD
    first, touch_action, tap = s.first, s.touch_action, s.tap

    # ---- Beside HTML, the canvas focused by the page before the module
    # loaded: it has the keyboard, and Tab walks in it.
    open_page("beside.html?scenario=shared&early=1", MOD)
    early = at(MOD)
    tab()
    early_tab = at(MOD)
    check(early["page"] == "wlx-canvas" and early["away"] == 0
          and early_tab["row"] == 1 and early_tab["page"] == "textarea",
          "beside: a canvas the page focused before the module loaded has the keyboard (%s), and Tab "
          "lands on the first row (%s)" % (early, early_tab))

    # ---- Beside HTML, the focus coming 150 ms after the press (as Firefox
    # may move it into a frame): frames that ran the press in between must not
    # let go of the field it focused.
    open_page("beside.html?scenario=shared&late=1", MOD)
    click_row("#wlx-canvas", 1)
    c.wait(0.3)
    type_text("ab")
    late = at(MOD)
    check(late["row"] == 1 and late["away"] == 0 and first(MOD) == "ab" and late["page"] == "textarea",
          "beside: a press whose focus comes 150 ms later still focuses the first field, which takes "
          "\"ab\" (%r; %s)" % (first(MOD), late))

    # ---- Beside HTML in one page.
    open_page("beside.html?scenario=shared", MOD)
    c.js("(() => { window.__dp = []; window.addEventListener('keydown',"
         " (e) => window.__dp.push([e.key, e.defaultPrevented])); return true; })()")
    click_row("#wlx-canvas", 1)
    focus("html_field")
    type_text("abc")
    c.wait(1.0)
    side = c.js("document.getElementById('html_field').value")
    side_at = at(MOD)
    focus("after")
    c.js("window.__dp.length = 0")
    press(" ", "Space", 32, text=" ")
    press("ArrowDown", "ArrowDown", 40)
    prevented = c.js("window.__dp")
    focus("html_field")
    tab()
    side_in = at(MOD)
    check(side == "abc" and side_at["page"] == "html_field" and side_at["away"] == 1
          and first(MOD) == "" and prevented == [[" ", False], ["ArrowDown", False]]
          and side_in["page"] == "textarea" and side_in["row"] == 1,
          "beside: after the first Wollix field was clicked, the page's field takes \"abc\" (%r) and keeps "
          "the focus (%s), the Wollix field nothing (%r); Space and ArrowDown on a page button are not "
          "cancelled (%s); Tab from the page's field comes in on the first row (%s)"
          % (side, side_at, first(MOD), prevented, side_in))

    # ---- Beside: Ctrl+wheel is the page's zoom, even where the list would move.
    # A listener after the host's records whether it cancelled, and cancels
    # itself so the page does not zoom.
    c.js("(() => { window.__wp = []; window.__wl = (e) => { window.__wp.push([e.ctrlKey, e.defaultPrevented]);"
         " e.preventDefault(); }; window.addEventListener('wheel', window.__wl, { passive: false });"
         " return true; })()")
    b = rect_of(c, "#wlx-canvas")
    x, y = b[0] + SHARED_PANEL[0], b[1] + SHARED_PANEL[1]
    c.call("Input.dispatchMouseEvent", type="mouseMoved", x=x, y=y)
    c.wait(0.3)
    c.call("Input.dispatchMouseEvent", type="mouseWheel", x=x, y=y, deltaX=0, deltaY=100)
    c.wait(0.4)
    c.call("Input.dispatchMouseEvent", type="mouseWheel", x=x, y=y, deltaX=0, deltaY=100, modifiers=2)
    c.wait(0.4)
    zoom = c.js("(() => { window.removeEventListener('wheel', window.__wl); return window.__wp; })()")
    check(zoom == [[False, True], [True, False]],
          "beside: over the list, the host cancels a plain wheel and leaves Ctrl+wheel to the page (%s)" % zoom)

    # ---- Beside: a tap elsewhere in the page gives it its panning back, even
    # where the canvas keeps the focus.
    c.call("Emulation.setTouchEmulationEnabled", enabled=True, maxTouchPoints=1)
    tap("#wlx-canvas", 100, SHARED_ROW[1])
    engaged = {"touch": touch_action(MOD), "page": at(MOD)["page"]}
    keeps = rect_of(c, "#keeps_focus")
    touch_tap(c, keeps[0] + 4, keeps[1] + keeps[3] / 2)
    outside = {"touch": touch_action(MOD), "page": at(MOD)["page"]}
    c.call("Emulation.setTouchEmulationEnabled", enabled=False)
    check(engaged["touch"] == "none" and engaged["page"] == "wlx-canvas"
          and outside["touch"] in TOUCH_PANS and outside["page"] == "wlx-canvas",
          "beside: a tap engages the canvas (%s); a tap on page content that keeps the focus on the "
          "canvas gives the page its panning back (%s)" % (engaged, outside))


def shared_scenario(report, chrome, base_url):
    """A page Wollix shares with other HTML. Only trusted keys (CDP input) move
    the browser's focus, so these are; focus emulation keeps the headless page
    focused. Each step reads where the browser's focus is, in the page and in the
    window holding the module, and which row of check_shared holds the focus."""
    s = shared_steps(report, chrome, base_url)
    s.c.call("Emulation.setFocusEmulationEnabled", enabled=True)
    shared_tab(s)
    shared_wheel(s)
    shared_touch(s)
    shared_beside(s)
    s.c.call("Emulation.setFocusEmulationEnabled", enabled=False)


def module_imports(path):
    node = shutil.which("node")
    if node is None:
        raise SetupError("node is needed to read a module's imports")
    js = ("const m = new WebAssembly.Module(require('fs').readFileSync(process.argv[1]));"
          "console.log(JSON.stringify(WebAssembly.Module.imports(m).map((i) => i.name)));")
    r = subprocess.run([node, "-e", js, path], capture_output=True, text=True)
    if r.returncode != 0:
        raise SetupError("could not read the imports of %s: %s" % (path, r.stderr.strip()))
    return json.loads(r.stdout)


def imports_scenario(report, module, published):
    own = module_imports(module)
    missing = [n for n in OPT_IN_IMPORTS if n not in own and n != "font_unload"]
    if missing:
        report.failure("imports", "-", "%s does not import %s, though it uses the calls"
                       % (os.path.relpath(module, ROOT), ", ".join(missing)))
    for path in published:
        found = [n for n in module_imports(path) if n in OPT_IN_IMPORTS]
        detail = "%s: %s" % (os.path.relpath(path, ROOT),
                             "imports %s" % ", ".join(found) if found else "none of the opt-in imports")
        if found:
            report.failure("imports", "-", detail)
        else:
            report.line("imports", "-", detail)


# --- host-tables: the values the web host mirrors by hand ---------------------

def _host_object(js, name):
    """The entries of `const NAME = { ... };` in the host as {key: int}. A value
    is an integer or `1 << n`."""
    m = re.search(r"const %s = \{(.*?)\};" % name, js, re.S)
    if m is None:
        raise SetupError("web/wollix_wasm.js has no %s table" % name)
    out = {}
    for k, v in re.findall(r"(\w+):\s*([0-9]+(?:\s*<<\s*[0-9]+)?)", m.group(1)):
        a = [int(x) for x in v.split("<<")]
        out[k] = a[0] << a[1] if len(a) == 2 else a[0]
    return out


def _host_const(js, name):
    m = re.search(r"const %s = ([0-9]+);" % name, js)
    if m is None:
        raise SetupError("web/wollix_wasm.js has no %s" % name)
    return int(m.group(1))


def _c_enum(header, type_name, prefix):
    """The members of `typedef enum { ... } TYPE;` as {name without prefix:
    value}, numbered as C numbers them (an explicit `= v`, `1 << n`, or the
    previous value plus one)."""
    m = re.search(r"typedef enum \{([^}]*)\}\s*%s;" % type_name, header)
    if m is None:
        raise SetupError("no %s enum" % type_name)
    out, nxt = {}, 0
    for item in re.sub(r"//[^\n]*", "", m.group(1)).split(","):
        item = item.strip()
        if not item:
            continue
        name, _, value = item.partition("=")
        if value.strip():
            a = [int(x) for x in value.split("<<")]
            nxt = a[0] << a[1] if len(a) == 2 else a[0]
        out[name.strip()[len(prefix):]] = nxt
        nxt += 1
    return out


def _c_struct_fields(header, type_name):
    m = re.search(r"typedef struct \{([^}]*)\}\s*%s;" % type_name, header)
    if m is None:
        raise SetupError("no %s struct" % type_name)
    body = re.sub(r"//[^\n]*", "", m.group(1))
    fields = []
    for decl in body.split(";"):
        decl = re.sub(r"\[[^\]]*\]", "", decl).strip()
        if decl:
            fields += [re.findall(r"\w+", part)[-1] for part in decl.split(",")]
    return fields


def _compare(report, what, host, c):
    """One report line per table: the entries match, or one failure per
    entry that differs or exists on one side only."""
    bad = ["%s: host %s, C %s" % (k, host.get(k, "-"), c.get(k, "-"))
           for k in sorted(set(host) | set(c), key=lambda k: (c.get(k, host.get(k)), k))
           if host.get(k) != c.get(k)]
    for b in bad:
        report.failure("host-tables", "-", "%s %s" % (what, b))
    if not bad:
        report.line("host-tables", "-", "%s: %d entries match" % (what, len(c)))


def host_tables_scenario(report):
    """The web host writes WLX_Input_State at byte offsets from its own table
    and mirrors the key codes, the modifier bits and the input-claim bits by
    value. The module asserts the offsets (the compiler holds the asserts to
    the struct); this check holds the host to the asserts, to the enums and to
    the claim bits, entry by entry, so a re-pack or a renumbering cannot leave
    the host behind unnoticed."""
    js = host_js()
    wasm_h = open(os.path.join(ROOT, "wollix_wasm.h")).read()
    core_h = open(os.path.join(ROOT, "wollix.h")).read()

    asserted = {f: int(v) for f, v in re.findall(
        r"_Static_assert\(offsetof\(WLX_Input_State, (\w+)\)\s*==\s*([0-9]+)", wasm_h)}
    size = re.search(r"_Static_assert\(sizeof\(WLX_Input_State\)\s*==\s*([0-9]+)", wasm_h)
    caps = re.search(r"WLX_INPUT_TEXT_BYTES == ([0-9]+) && WLX_INPUT_PREEDIT_BYTES == ([0-9]+)", wasm_h)
    if not asserted or size is None or caps is None:
        raise SetupError("wollix_wasm.h: the WLX_Input_State asserts were not found")

    fields = _c_struct_fields(core_h, "WLX_Input_State")
    unasserted = [f for f in fields if f not in asserted]
    for f in unasserted:
        report.failure("host-tables", "-", "WLX_Input_State.%s has no offset assert in "
                       "wollix_wasm.h" % f)
    if not unasserted:
        report.line("host-tables", "-", "WLX_Input_State: all %d fields asserted" % len(fields))

    _compare(report, "INPUT_OFFSETS", _host_object(js, "INPUT_OFFSETS"), asserted)
    queue = re.search(r"#define WLX_KEY_QUEUE_PRESSES ([0-9]+)", core_h)
    if queue is None:
        raise SetupError("wollix.h: WLX_KEY_QUEUE_PRESSES was not found")
    _compare(report, "sizes",
             {"INPUT_TEXT_BYTES": _host_const(js, "INPUT_TEXT_BYTES"),
              "INPUT_PREEDIT_BYTES": _host_const(js, "INPUT_PREEDIT_BYTES"),
              "WLX_KEY_COUNT": _host_const(js, "WLX_KEY_COUNT"),
              "KEY_QUEUE_FRAMES": _host_const(js, "KEY_QUEUE_FRAMES")},
             {"INPUT_TEXT_BYTES": int(caps.group(1)),
              "INPUT_PREEDIT_BYTES": int(caps.group(2)),
              "WLX_KEY_COUNT": _c_enum(core_h, "WLX_Key_Code", "WLX_KEY_")["COUNT"],
              "KEY_QUEUE_FRAMES": int(queue.group(1))})
    keys = _c_enum(core_h, "WLX_Key_Code", "WLX_KEY_")
    keys.pop("COUNT")
    _compare(report, "WLX_KEY", _host_object(js, "WLX_KEY"), keys)
    _compare(report, "WLX_MOD", _host_object(js, "WLX_MOD"),
             _c_enum(core_h, "WLX_Key_Mod", "WLX_MOD_"))
    claims = {}
    for name, shift in re.findall(r"#define WLX_WASM_CLAIM_(\w+)\s+\(1u << ([0-9]+)\)", wasm_h):
        words = name.lower().split("_")
        claims[words[0] + "".join(w.capitalize() for w in words[1:])] = 1 << int(shift)
    if not claims:
        raise SetupError("wollix_wasm.h: the WLX_WASM_CLAIM_* bits were not found")
    _compare(report, "CLAIM_BITS", _host_object(js, "CLAIM_BITS"), claims)


def serve_for_a_look(module):
    site = make_site(module)
    srv = serve(site)
    base = "http://127.0.0.1:%d/index.html" % srv.server_address[1]
    print("web_check: serving the check pages; open them in a browser:")
    print("  %s?scenario=editor&face=1   the 10 MiB log in JetBrains Mono" % base)
    print("  %s?scenario=editor&face=0   the same in the default face" % base)
    print("  %s?scenario=fonts           start-up face, a face that arrives %.0f s after"
          % (base, LATE_DELAY))
    print("      frame %d (the third line swaps to JetBrains Mono Bold), a missing file"
          % LATE_FRAME)
    print("Throttle the connection in DevTools (Network: Fast 3G) to see the start-up")
    print("wait and the swap at a slower pace. Ctrl-C stops the server.")
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        pass
    finally:
        srv.shutdown()
        shutil.rmtree(site, ignore_errors=True)
    return 0


def option(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


def main():
    if "--host-tables" in sys.argv:
        report = Report(enforce=True)
        try:
            host_tables_scenario(report)
        except SetupError as e:
            print("web_check: %s" % e)
            return 2
        return 1 if report.failed else 0
    module = option("--module", os.path.join(ROOT, "dist", "web-check", "text_check.wasm"))
    nocache = option("--module-nocache")
    published = [p for p in (option("--published") or "").split(",") if p]
    for m in [module, nocache] + published:
        if m and not os.path.exists(m):
            print("web_check: %s not found; build it with `make web-check`" % m)
            return 2
    if "--serve" in sys.argv:
        return serve_for_a_look(module)
    report = Report(enforce="--report" not in sys.argv)
    try:
        host_tables_scenario(report)
    except SetupError as e:
        print("web_check: %s" % e)
        return 2
    chrome_bin = find_binary("WEB_CHECK_CHROME", ("google-chrome", "chromium", "chromium-browser"))
    if chrome_bin is None:
        print("web_check: no Chrome or Chromium found (set WEB_CHECK_CHROME)")
        return 2
    firefox_bin = None if "--no-firefox" in sys.argv else find_binary(
        "WEB_CHECK_FIREFOX", ("firefox",))

    site = make_site(module, nocache)
    srv = serve(site)
    base_url = "http://127.0.0.1:%d/index.html" % srv.server_address[1]
    chrome = None
    try:
        chrome = Chrome(chrome_bin)
        print("web_check: %s; module %s" % (chrome.version, os.path.relpath(module, ROOT)))
        chrome.open("%s?scenario=accuracy&faces=%s" % (base_url, ",".join(map(str, FACES))))
        accuracy_rows(report, "chrome", chrome.cdp.js("window.__wc.result.accuracy"))
        spacing_scenario(report, chrome)
        for face in FACES:
            editor_scenarios(report, chrome, base_url, face)
            scale_scenario(report, chrome, base_url, face)
        fonts_scenario(report, chrome, base_url)
        startup_variant(report, chrome, base_url, "fonts-schedule",
                        "init asks for a frame during the hold", False)
        startup_variant(report, chrome, base_url, "fonts-copy",
                        "Ctrl+C during the hold", True)
        zoom_scenario(report, chrome, base_url)
        keys_scenario(report, chrome, base_url)
        shortcuts_scenario(report, chrome, base_url)
        clipboard_scenario(report, chrome, base_url)
        shared_scenario(report, chrome, base_url)
        chrome.open(base_url + "?scenario=shapes")
        shapes_rows(report, "chrome", chrome.cdp.js("window.__wc.result.shapes"))
        textures_row(report, "chrome", chrome.cdp.js("window.__wc.result.textures"))
        if nocache:
            chrome.open("%s?module=text_check_nocache.wasm&scenario=accuracy&faces=%s"
                        % (base_url, ",".join(map(str, FACES))))
            accuracy_rows(report, "nocache", chrome.cdp.js("window.__wc.result.accuracy"))
        chrome.close()
        chrome = None
        if firefox_bin:
            ua, got = run_firefox(firefox_bin, base_url,
                                  "scenario=accuracy&faces=" + ",".join(map(str, FACES)))
            print("web_check: %s" % ua.split(") ", 1)[-1])
            accuracy_rows(report, "firefox", got["accuracy"])
            _, got = run_firefox(firefox_bin, base_url, "scenario=shapes")
            shapes_rows(report, "firefox", got["shapes"])
            textures_row(report, "firefox", got["textures"])
        else:
            print("web_check: Firefox not run")
        imports_scenario(report, module, published)
    except SetupError as e:
        print("web_check: %s" % e)
        return 2
    except Exception as e:
        # Exit 1 means a bound failed; anything unexpected is "could not run".
        print("web_check: the check could not run: %s: %s" % (type(e).__name__, e))
        return 2
    finally:
        if chrome is not None:
            chrome.close()
        srv.shutdown()
        shutil.rmtree(site, ignore_errors=True)
    if report.failed:
        print("web_check: %d failed" % report.failed)
        return 1
    print("web_check: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
