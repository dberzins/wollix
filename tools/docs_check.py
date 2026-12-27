#!/usr/bin/env python3
"""docs_check.py - the documentation gate (`make docs-check`).

Run from the repository root with Python 3 and nothing beyond the standard
library. Eleven checks, each reporting a count; the exit status is non-zero
when any check finds a problem.

  blocks      Every fenced `c` and `cpp` block of README.md and docs/*.md
              compiles with -fsyntax-only (gcc and g++, in parallel) against
              the headers. A block is a fragment: a prelude of the standard
              headers, wollix.h and wollix_editor.h (plus a backend's
              headers when the block names it) comes first, then the block,
              wrapped in a function when it is statements. A block that
              includes wollix.h itself keeps its lines up to that #include
              ahead of the prelude (a #define there must come first), and a
              doc listed in IMPLEMENTATION_DOCS compiles with
              WOLLIX_IMPLEMENTATION, since its examples call internals. The reader's own variables
              stay undeclared, so only two kinds of diagnostic fail: the
              API-shape classes (an unknown field or member, an undeclared
              wlx_ or WLX_ name, an integer where a pointer belongs or the
              reverse) and any fatal error, such as a header that
              cannot be found, which would otherwise leave the block
              unchecked.
  examples    The examples a test runs (RUN_EXAMPLES) are the same text in the
              doc and in the file the test includes: compiling an example
              does not show that it works.
  pair        README's "Using from C++" pair compiles and links (Raylib).
  anchors     Every [text](#anchor) and [text](FILE.md#anchor) in README.md,
              CHANGELOG.md and docs/*.md names a heading or an anchor.
  names       Every wlx_ or WLX_ name in README.md and docs/*.md, outside a
              link target, exists in the headers, the web host or the build
              files, or is on ALLOWED_NAMES below with its reason. Every
              wlx_ name in an entry heading of docs/API_REFERENCE.md (###
              and deeper; a ## section names a family) is declared where
              another source file can call it: wollix.h before its
              `#endif // WOLLIX_H_`, or a companion header before its
              implementation section (all of an adapter header, which has
              none), as a prototype, a definition or a macro.
  records     No tracked file except .gitignore names a decision record
              number, a path under the development records directory, or a
              plan decision id: those records are not published, so a public
              file states its rule or links a public doc instead.
  registries  The default-option macros, the defaults functions and the
              rows of tests/option_structs.h are one set.
  options     Every option table (a table of README.md or docs/*.md whose
              first column is Field or Option and which has a Default
              column) resolves to its structs by its intro (the paragraph
              directly above it), else by its heading: the one WLX_*_Opt
              named there, or the WLX_*_FIELDS groups named there, checked
              against every struct that embeds them. A table that resolves
              to none, or whose intro names two structs, fails. Each Default cell that is
              one code span is compiled and run against the struct's
              wlx_<x>_opt_defaults(): the column shows the value the struct
              holds, and a value resolved at use follows in parentheses,
              "`WLX_UNSET` (10)". Any other cell is prose: skipped, counted.
  rules       Every field of every option struct in tests/option_structs.h,
              declared in the struct or in a WLX_*_FIELDS group it embeds,
              opens its comment with its unset rule: [Z], [U], [U signed],
              [gap], [0 unset] or [literal], or a group field's
              "[rule; rule2 in WLX_X_Opt]" for a struct that differs. The
              struct's wlx_<x>_opt_defaults() must hold WLX_UNSET in a
              [U] or [U signed] field and zero in a [Z] or [gap] field.
  identity    The tagline and the sentence that say what Wollix is
              (IDENTITY_TAGLINE and IDENTITY_SENTENCE below) appear, word
              for word, at each site that states them (IDENTITY_SITES):
              README.md, the wollix.h header comment,
              docs/API_REFERENCE.md, the vcpkg port's description and the
              three published pages, web/site/index.html (the front page),
              web/wollix_dashboard.html and web/wollix_wasm.html. No
              tracked file except CHANGELOG.md carries a description the
              project has retired.
  site        The front page, web/site/index.html, states the release it
              names: every x.y.z version in it (outside its icons' path
              data) equals WOLLIX_VERSION, its quick-start sample compiles
              with warnings as errors (an object, not linked; the backend
              headers as system headers), and every
              github.com/dberzins/wollix/{blob,tree}/main/<path> link names
              a tracked file or directory.

Environment:
  DOCS_CC, DOCS_CXX   compilers (default gcc, g++)
  DOCS_INCLUDES       include directories for the backend headers, separated
                      by spaces or colons (default: ~/opt/raylib/include,
                      ~/opt/sdl3/include, ~/opt/sdl3_ttf/include)
  DOCS_LINK           link flags for the README pair (default: Raylib from
                      ~/opt/raylib/lib, as the Makefile links it)
  DOCS_JOBS           parallel compiles (default: the CPU count)
"""

import concurrent.futures
import glob
import html
import os
import re
import shlex
import subprocess
import sys
import tempfile

ROOT = os.getcwd()
HOME = os.path.expanduser("~")
CC = os.environ.get("DOCS_CC", "gcc")
CXX = os.environ.get("DOCS_CXX", "g++")
_inc = os.environ.get("DOCS_INCLUDES")
INCLUDES = ([p for p in re.split(r"[\s:]+", _inc) if p] if _inc is not None else
            [HOME + "/opt/raylib/include", HOME + "/opt/sdl3/include", HOME + "/opt/sdl3_ttf/include"])
LINK = shlex.split(os.environ.get(
    "DOCS_LINK", "-L%s/opt/raylib/lib -lraylib -lGL -lm -ldl -lpthread -lrt -lX11" % HOME))
JOBS = int(os.environ.get("DOCS_JOBS", "0")) or os.cpu_count() or 4

DOC_FILES = ["README.md"] + sorted(glob.glob("docs/*.md"))
HEADERS = ["wollix.h", "wollix_editor.h", "wollix_raylib.h", "wollix_sdl3.h", "wollix_wasm.h"]

# Names the docs may use although no header defines them, each with why.
ALLOWED_NAMES = {
    "wlx_scroll_panel": "the family name of the wlx_scroll_panel_begin / _end pair",
    "wlx_list_clipper": "the family name of the wlx_list_clipper_begin / _height / _end calls",
    "wlx_menu": "the family name of the wlx_menu_begin / _item / _end calls",
    "wlx_image_label": "named to say that no such function exists",
    "wlx_label_image": "named to say that no such function exists",
    "wlx_image_button": "named to say that no such function exists",
    "wlx_checkbox_tex": "the removed compatibility macro, named as removed",
    "wlx_inputbox_handle_keys": "a removed internal, named in the undo model's history",
    "WLX_State_Flags": "a future enum the design system describes",
    "wlx_gallery_raylib_perf": "a perf output file name",
    "wlx_gallery_raylib_summary": "a perf output file name",
    "wlx_gallery_sdl3_perf": "a perf output file name",
    "wlx_gallery_sdl3_summary": "a perf output file name",
}

# Docs whose examples call the implementation's internal helpers.
IMPLEMENTATION_DOCS = {
    "docs/CORE_PATTERNS_GUIDE.md": "the internal guide to the implementation's patterns",
}

failures = {}


def report(check, msg):
    failures.setdefault(check, []).append(msg)
    print("%s: %s" % (check, msg))


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


# ============================================================================
# blocks
# ============================================================================

# The compilers run under LC_ALL=C, so they quote with ASCII apostrophes;
# the typographic quotes a UTF-8 locale uses are accepted too, since a
# pattern that misses its quote fails silently.
Q = "['\u2018\u2019]"
API_C = re.compile(r"has no member named|unknown field|"
                   r"makes pointer from integer|makes integer from pointer|"
                   r"implicit declaration of function " + Q + r"(wlx_|WLX_)|"
                   + Q + r"(wlx_|WLX_)\w*" + Q + r" undeclared|unknown type name " + Q + r"WLX_")
API_CXX = re.compile(r"has no member named|" + Q + r"(wlx_|WLX_)\w*" + Q + r" was not declared in this scope|"
                     + Q + r"WLX_\w*" + Q + r" does not name a type|"
                     + Q + r"(wlx_|WLX_)\w*" + Q + r" has not been declared")
COMPILER_ENV = dict(os.environ, LC_ALL="C", LANG="C")
FATAL = re.compile(r"fatal error:")
FILESCOPE = re.compile(r"^(#include|#define|typedef|struct\s|enum\s|static\s|extern\s|"
                       r"(const\s+)?[A-Za-z_][\w\s\*]*\s+\**[A-Za-z_]\w*\s*\([^;]*\)\s*\{?\s*$)",
                       re.M)
PERF = re.compile(r"wlx_perf_|WLX_Perf_|WLX_PERF\b")


def fenced_blocks(path):
    out, lines, i = [], read(path).split("\n"), 0
    while i < len(lines):
        m = re.match(r"^\s*```\s*(c|C|cpp|c\+\+)\s*$", lines[i])
        if m:
            lang = "cpp" if m.group(1).lower() in ("cpp", "c++") else "c"
            start, body = i + 1, []
            i += 1
            while i < len(lines) and not re.match(r"^\s*```\s*$", lines[i]):
                body.append(lines[i])
                i += 1
            out.append((lang, start + 1, body))
        i += 1
    return out


def split_head(body):
    """A block that includes wollix.h itself: its lines up to and including
    that #include, and the rest. Any other block: no head."""
    for k, line in enumerate(body):
        if re.match(r'^\s*#\s*include\s*[<"]wollix\.h[>"]', line):
            return body[:k + 1], body[k + 1:]
    return [], body


def prelude(src, lang, impl):
    p = ["#define WOLLIX_IMPLEMENTATION"] if impl else []
    if lang == "c":
        p += ["#include <stdio.h>", "#include <stdbool.h>", "#include <string.h>",
              "#include <stdint.h>", "#include <inttypes.h>", "#include <stdlib.h>"]
    else:
        p += ["#include <stdio.h>", "#include <string.h>", "#include <stdint.h>"]
    tail = ['#include "wollix.h"', '#include "wollix_editor.h"']
    if re.search(r"raylib|ClearBackground|DrawText|InitWindow|\bColor\b|wlx_\w*raylib", src):
        p.insert(0, '#include "raylib.h"')
        tail.append('#include "wollix_raylib.h"')
    if re.search(r"SDL_|sdl3", src):
        p.insert(0, "#include <SDL3/SDL.h>")
        p.insert(1, "#include <SDL3_ttf/SDL_ttf.h>")
        tail.append('#include "wollix_sdl3.h"')
    if re.search(r"wlx_\w*wasm|WLX_\w*Wasm|WLX_WASM", src):
        tail.append('#include "wollix_wasm.h"')
    return p, tail


def compile_block(job):
    path, lang, line, body = job
    src = "\n".join(body)
    head, rest = split_head(body)
    pre, tail = prelude(src, lang, path in IMPLEMENTATION_DOCS)
    rest_src = "\n".join(rest)
    if FILESCOPE.search(rest_src) or not rest_src.strip():
        wrapped = rest_src
    else:
        wrapped = "void wlx_docs_fragment(WLX_Context *ctx) {\n" + rest_src + "\n}\n"
    text = "\n".join(pre) + "\n"
    text += '#line %d "%s"\n' % (line, path) + "\n".join(head) + "\n"
    text += "\n".join(tail) + "\n"
    text += '#line %d "%s"\n' % (line + len(head), path) + wrapped + "\n"
    suffix = ".cpp" if lang == "cpp" else ".c"
    fd, name = tempfile.mkstemp(suffix=suffix, prefix="wlx_docs_")
    with os.fdopen(fd, "w", encoding="utf-8") as t:
        t.write(text)
    flags = ["-fsyntax-only", "-I" + ROOT] + ["-I" + d for d in INCLUDES]
    if PERF.search(src):
        flags.append("-DWLX_PERF")
    if lang == "cpp":
        cmd = [CXX, "-std=c++11"] + flags + [name]
    else:
        cmd = [CC, "-std=c11"] + flags + [name]
    r = subprocess.run(cmd, capture_output=True, text=True, env=COMPILER_ENV)
    os.unlink(name)
    # A diagnostic counts when it is located in the doc, or when it is
    # located in a header inside a macro the block expands (a short-name
    # alias, say): gcc then follows it with an "in expansion of macro" note
    # located in the doc. Diagnostics the headers raise on their own (an
    # adapter included without WOLLIX_IMPLEMENTATION) are not the block's.
    api = API_CXX if lang == "cpp" else API_C
    diag = re.compile(r": (fatal )?(error|warning):")
    lines = r.stderr.split("\n")
    bad = []
    for k, d in enumerate(lines):
        if not (FATAL.search(d) or api.search(d)):
            continue
        d = d.replace(name, "%s:%d (prelude)" % (path, line))
        if d.startswith(path) or FATAL.search(d):
            bad.append(d)
            continue
        for note in lines[k + 1:]:
            if diag.search(note):
                break
            if note.startswith(path) and "in expansion of macro" in note:
                bad.append("%s (from %s)" % (note.split(": note:")[0], d))
                break
    return path, line, bad


def check_blocks():
    jobs = []
    for f in DOC_FILES:
        for lang, line, body in fenced_blocks(f):
            jobs.append((f, lang, line, body))
    with concurrent.futures.ThreadPoolExecutor(max_workers=JOBS) as ex:
        results = list(ex.map(compile_block, jobs))
    n_bad = 0
    for path, line, bad in results:
        for d in bad:
            report("blocks", d)
        n_bad += 1 if bad else 0
    langs = sum(1 for j in jobs if j[1] == "cpp")
    print("blocks: %d (%d C++), %d failing" % (len(jobs), langs, n_bad))


# ============================================================================
# examples
# ============================================================================

# Examples a test runs. The block under the heading has to be the text of the
# file the test includes, whose comment at the top does not count.
RUN_EXAMPLES = [
    ("docs/WIDGETS.md", "### Which widget has the focus", "tests/fixtures/example_out_focused.h"),
    ("docs/WIDGETS.md", "### Focusing a widget from code", "tests/fixtures/example_take_focus.h"),
    ("docs/WIDGETS.md", "### Moving with the arrow keys", "tests/fixtures/example_arrow_nav.h"),
    ("docs/WIDGETS.md", "### Sounds", "tests/fixtures/example_sounds.h"),
    ("docs/WIDGETS.md", "### Under a text field", "tests/fixtures/example_suggestions.h"),
    ("docs/WIDGETS.md", "### Shapes in a slot of your own", "tests/fixtures/example_draw_shapes.h"),
    ("docs/WIDGETS.md", "### Text in a box of your own", "tests/fixtures/example_draw_text_in.h"),
    ("docs/WIDGETS.md", "### Minimal example: a list and a number", "tests/fixtures/example_stepper.h"),
    ("docs/LAYOUT_MODEL.md", "### Interactive containers", "tests/fixtures/example_clickable_row.h"),
    ("docs/API_REFERENCE.md", "#### Interactive containers", "tests/fixtures/example_clickable_row.h"),
    ("docs/API_REFERENCE.md", "### Loading fonts for Raylib", "tests/fixtures/example_raylib_font.h"),
]


def check_examples():
    for doc, heading, fixture in RUN_EXAMPLES:
        sec = read(doc).split("\n" + heading + "\n", 1)
        m = re.search(r"```c\n(.*?)```", sec[1], re.S) if len(sec) == 2 else None
        if m is None:
            report("examples", "%s: no C example under \"%s\"" % (doc, heading))
        elif read(fixture).split("\n\n", 1)[-1] != m.group(1):
            report("examples", "%s: the example under \"%s\" is not the one in %s, which a test runs"
                   % (doc, heading, fixture))
    print("examples: %d run by a test, %d problems" % (len(RUN_EXAMPLES), len(failures.get("examples", []))))


# ============================================================================
# pair
# ============================================================================

def check_pair():
    s = read("README.md")
    sec = s[s.index("## Using from C++"):]
    c = re.search(r"```c\n(.*?)```", sec, re.S).group(1)
    cpp = re.search(r"```cpp\n(.*?)```", sec, re.S).group(1)
    d = tempfile.mkdtemp(prefix="wlx_docs_pair_")
    open(os.path.join(d, "wollix_impl.c"), "w").write(c)
    open(os.path.join(d, "main.cpp"), "w").write(cpp)
    inc = ["-I" + ROOT] + ["-I" + p for p in INCLUDES]
    steps = [
        [CC, "-std=c11", "-Wall", "-Wextra", "-Wno-override-init", "-Wno-override-init-side-effects"]
        + inc + ["-c", os.path.join(d, "wollix_impl.c"), "-o", os.path.join(d, "wollix_impl.o")],
        [CXX, "-std=c++11", "-Wall", "-Wextra"] + inc
        + ["-c", os.path.join(d, "main.cpp"), "-o", os.path.join(d, "main.o")],
        [CXX, "-o", os.path.join(d, "hello"), os.path.join(d, "wollix_impl.o"),
         os.path.join(d, "main.o")] + LINK,
    ]
    for cmd in steps:
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            report("pair", "%s failed:\n%s" % (os.path.basename(cmd[0]), r.stderr.strip()))
            break
    for name in os.listdir(d):
        os.unlink(os.path.join(d, name))
    os.rmdir(d)
    print("pair: %s" % ("fails" if "pair" in failures else "compiles and links"))


# ============================================================================
# anchors
# ============================================================================

def slug(h):
    h = h.strip().lower()
    h = re.sub(r"[^\w\- ]", "", h)
    return h.replace(" ", "-")


def check_anchors():
    files = ["README.md", "CHANGELOG.md"] + sorted(glob.glob("docs/*.md"))
    anchors = {}
    for f in files:
        seen, s, fence = {}, set(), False
        for line in read(f).split("\n"):
            if line.startswith("```"):
                fence = not fence
                continue
            if fence:
                continue
            m = re.match(r"^(#{1,6})\s+(.*?)\s*#*\s*$", line)
            if m:
                b = slug(m.group(2))
                n = seen.get(b, 0)
                seen[b] = n + 1
                s.add(b if n == 0 else "%s-%d" % (b, n))
            for a in re.findall(r'<a\s+(?:name|id)="([^"]+)"', line):
                s.add(a)
        anchors[os.path.normpath(f)] = s
    links = 0
    for f in files:
        fence = False
        for i, line in enumerate(read(f).split("\n"), 1):
            if line.startswith("```"):
                fence = not fence
                continue
            if fence:
                continue
            for target in re.findall(r"\]\(([^)\s]*#[^)\s]+)\)", line):
                path, _, frag = target.partition("#")
                if path.startswith("http"):
                    continue
                links += 1
                tf = os.path.normpath(os.path.join(os.path.dirname(f), path)) if path else os.path.normpath(f)
                if tf not in anchors:
                    if not os.path.exists(tf):
                        report("anchors", "%s:%d: missing file %s" % (f, i, path))
                    continue
                if frag not in anchors[tf]:
                    report("anchors", "%s:%d: #%s is not a heading or anchor of %s" % (f, i, frag, tf))
    print("anchors: %d links, %d unresolved" % (links, len(failures.get("anchors", []))))


# ============================================================================
# names
# ============================================================================

NAME = re.compile(r"\b(?:wlx|WLX)_[A-Za-z0-9_]+")


COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
# A declaration or definition starts in column 0: its return type and
# qualifiers, then the name. A call inside a body or a macro is indented.
DECLARED = re.compile(r"^(?!#)[A-Za-z_][^\n;{}()]*?\b(wlx_\w+)\s*\(", re.M)
DEFINED_MACRO = re.compile(r"^#\s*define\s+(wlx_\w+)", re.M)


def public_part(path):
    """The part of a header another source file sees: wollix.h up to its
    include guard's end, a companion header up to its implementation
    section, or all of a header without one (the adapters)."""
    text = read(path)
    end = text.find("#endif // WOLLIX_H_") if path == "wollix.h" else text.find("#ifdef WOLLIX_IMPLEMENTATION")
    return text if end < 0 else text[:end]


def public_names():
    names = set()
    for f in HEADERS:
        code = COMMENT.sub("", public_part(f))
        names.update(DECLARED.findall(code))
        names.update(DEFINED_MACRO.findall(code))
    return names


def check_public_headings(known):
    public = public_names()
    headings = 0
    for i, line in enumerate(read("docs/API_REFERENCE.md").split("\n"), 1):
        if not re.match(r"^#{3,6}\s", line):
            continue                                      # a ## section names a family
        for name in re.findall(r"`(wlx_\w+)`", line):
            headings += 1
            if name in public:
                continue
            where = "only in an implementation section" if name in known else "in no header"
            report("names", "docs/API_REFERENCE.md:%d: %s is documented but declared %s" % (i, name, where))
    return headings


def check_names():
    known = set()
    for f in HEADERS + glob.glob("web/*.js") + glob.glob("web/*.h") + ["Makefile", "CMakeLists.txt"]:
        if os.path.exists(f):
            with open(f, encoding="utf-8", errors="replace") as h:
                known.update(NAME.findall(h.read()))
    used = 0
    allowed_seen = set()
    for f in DOC_FILES:
        for i, line in enumerate(read(f).split("\n"), 1):
            stripped = re.sub(r"\]\([^)]*\)", "]()", line)   # link targets are the anchors check's
            for name in NAME.findall(stripped):
                if name.endswith("_"):
                    continue                                  # a prefix: WLX_SIZE_*
                used += 1
                if name in known:
                    continue
                if name in ALLOWED_NAMES:
                    allowed_seen.add(name)
                    continue
                report("names", "%s:%d: %s is in no header, host or build file" % (f, i, name))
    for name in sorted(set(ALLOWED_NAMES) - allowed_seen):
        report("names", "ALLOWED_NAMES lists %s, which no doc uses any more" % name)
    for name in sorted(set(ALLOWED_NAMES) & known):
        report("names", "ALLOWED_NAMES lists %s, which a header now defines" % name)
    headings = check_public_headings(known)
    print("names: %d uses, %d allowed names, %d API heading names checked, %d problems"
          % (used, len(ALLOWED_NAMES), headings, len(failures.get("names", []))))


# ============================================================================
# records
# ============================================================================

# Built so that this file does not match its own patterns.
RECORD_PATTERNS = [
    (re.compile(r"\bA" + r"DR[ _-]?\d{2,3}\b"), "a decision record number"),
    (re.compile(r"\bdocs/" + r"dev\b"), "a development records path"),
    (re.compile(r"\b" + r"D\d{1,3}\b"), "a plan decision id"),
]
RECORD_EXEMPT = {".gitignore"}


def check_records():
    r = subprocess.run(["git", "ls-files", "-z"], capture_output=True)
    if r.returncode != 0:
        report("records", "git ls-files failed: %s" % r.stderr.decode(errors="replace").strip())
        print("records: not run")
        return
    files = [f for f in r.stdout.decode().split("\0") if f and f not in RECORD_EXEMPT]
    scanned = 0
    for f in files:
        try:
            with open(f, "rb") as h:
                data = h.read()
        except OSError:
            continue
        if b"\0" in data:
            continue
        try:
            text = data.decode("utf-8")
        except UnicodeDecodeError:
            continue
        scanned += 1
        for i, line in enumerate(text.split("\n"), 1):
            for pat, what in RECORD_PATTERNS:
                m = pat.search(line)
                if m:
                    report("records", "%s:%d: %s names %s" % (f, i, m.group(0), what))
    print("records: %d tracked text files, %d citations" % (scanned, len(failures.get("records", []))))


# ============================================================================
# registries
# ============================================================================

def check_registries():
    src = "".join(read(h) for h in HEADERS)
    macros = set(re.findall(r"#define wlx_default_(\w+)_opt\(", src))
    funcs = set(re.findall(r"WLXDEF\s+WLX_\w+_Opt\s+wlx_(\w+)_opt_defaults\s*\(\s*void\s*\)\s*;", src))
    rows = set(re.findall(r"X\((\w+),\s*WLX_\w+_Opt", read("tests/option_structs.h")))
    for name, got in (("default-option macros", macros), ("defaults functions", funcs),
                      ("option_structs.h rows", rows)):
        for stem in sorted((macros | funcs | rows) - got):
            report("registries", "%s: no entry for %s" % (name, stem))
    print("registries: %d option structs (macros %d, functions %d, rows %d), %d problems"
          % (len(macros | funcs | rows), len(macros), len(funcs), len(rows),
             len(failures.get("registries", []))))


# ============================================================================
# options
# ============================================================================

def option_registry():
    """Stem, type and embedded groups of every option struct, the groups
    nested in each group, and the struct types by name."""
    text = read("tests/option_structs.h")
    structs = {}
    for m in re.finditer(r"\bX\((\w+),\s*(WLX_\w+_Opt),", text):
        depth, k = 1, m.end()
        while k < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[k], 0)
            k += 1
        groups = re.findall(r"G\((\w+)\)", text[m.end():k])
        structs[m.group(2)] = (m.group(1), set("WLX_%s_FIELDS" % g for g in groups))
    nested = {}
    src = "".join(read(h) for h in HEADERS)
    for m in re.finditer(r"#define (WLX_\w+_FIELDS)[ \t]*\\\n((?:.*\\\n)*.*)", src):
        nested[m.group(1)] = set(re.findall(r"\b(WLX_\w+_FIELDS)\b", m.group(2)))
    return structs, nested


def embeds(groups, nested, group):
    seen, todo = set(), list(groups)
    while todo:
        g = todo.pop()
        if g in seen:
            continue
        seen.add(g)
        todo.extend(nested.get(g, ()))
    return group in seen


CELL_MECH = re.compile(r"^`([^`]+)`(\s*\(.*\))?$")
SIDES = ("top", "right", "bottom", "left")


def row_fields(cell):
    """The field names a Field cell lists: `a`; `a` / `b`; `a_top/right/bottom/left`;
    `a_top` / `_right` / ...; `a` (+ per-side), which checks `a` alone. None for a
    cell that is not a field list (an italic group row)."""
    cell = re.sub(r"\s*\(\+ per-side\)$", "", cell)
    parts = [p.strip() for p in re.split(r"\s+/\s+", cell)]
    names = []
    for part in parts:
        m = re.match(r"^`(\w+)`$", part)
        if m and m.group(1).startswith("_") and names:
            stem = re.sub(r"_(top|right|bottom|left)$", "", names[0])
            names.append(stem + m.group(1))
        elif m:
            names.append(m.group(1))
        else:
            m = re.match(r"^`(\w+)_top/right/bottom/left`$", part)
            if not m:
                return None
            names += ["%s_%s" % (m.group(1), side) for side in SIDES]
    return names


def row_defaults(cell, n):
    """The Default cell split to match n fields: one value for all, or one
    per field; None where a value is prose."""
    parts = [p.strip() for p in re.split(r"\s+/\s+", cell)] if n > 1 else [cell.strip()]
    if len(parts) == 1:
        parts = parts * n
    if len(parts) != n:
        return [None] * n
    out = []
    for part in parts:
        m = CELL_MECH.match(part)
        out.append(m.group(1) if m else None)
    return out


def option_tables():
    """(doc, header line, heading, intro, [(row line, field, default cell)])"""
    out = []
    for doc in DOC_FILES:
        lines = read(doc).split("\n")
        i, fence, heading = 0, False, ""
        while i < len(lines):
            line = lines[i]
            if line.startswith("```"):
                fence = not fence
            if fence or line.startswith("```"):
                i += 1
                continue
            if line.startswith("#"):
                heading = line
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if line.startswith("|") and cells and cells[0] in ("Field", "Option") and "Default" in cells:
                di = cells.index("Default")
                k = i - 1
                while k >= 0 and not lines[k].strip():
                    k -= 1
                para = []
                while (k >= 0 and lines[k].strip() and not lines[k].startswith(("#", "|", "```"))):
                    para.append(lines[k])
                    k -= 1
                intro = " ".join(reversed(para))
                rows, j = [], i + 2
                while j < len(lines) and lines[j].startswith("|"):
                    rc = [c.strip() for c in lines[j].strip().strip("|").split("|")]
                    names = row_fields(rc[0]) if rc else None
                    if names and len(rc) > di:
                        for name, value in zip(names, row_defaults(rc[di], len(names))):
                            rows.append((j + 1, name, value))
                    j += 1
                out.append((doc, i + 1, heading, intro, rows))
                i = j
                continue
            i += 1
    return out


def check_options():
    structs, nested = option_registry()
    tables = option_tables()
    checks, prose, resolved = [], 0, 0
    for doc, line, heading, intro, rows in tables:
        in_intro = sorted(set(re.findall(r"`(WLX_\w+_Opt)`", intro)))
        i_groups = sorted(set(re.findall(r"`(WLX_\w+_FIELDS)`", intro)))
        h_groups = sorted(set(re.findall(r"`(WLX_\w+_FIELDS)`", heading)))
        h_structs = sorted(set(re.findall(r"`(WLX_\w+_Opt)`", heading)))
        if len(in_intro) == 1:
            targets = [in_intro[0]]
        elif len(in_intro) > 1:
            report("options", "%s:%d: the table's intro names %s; it must name one struct"
                   % (doc, line, ", ".join(in_intro)))
            continue
        elif i_groups or h_groups:
            h_groups = i_groups or h_groups
            targets = sorted(t for t, (_, g) in structs.items()
                             if any(embeds(g, nested, grp) for grp in h_groups))
        elif len(h_structs) == 1:
            targets = h_structs
        else:
            report("options", "%s:%d: the table names no option struct or field group "
                   "(name one in the paragraph above it)" % (doc, line))
            continue
        unknown = [t for t in targets if t not in structs]
        if unknown or not targets:
            report("options", "%s:%d: %s is not in tests/option_structs.h"
                   % (doc, line, ", ".join(unknown) or ", ".join(h_groups)))
            continue
        resolved += 1
        for rline, field, value in rows:
            if value is None:
                prose += 1
                continue
            for t in targets:
                checks.append((doc, rline, t, structs[t][0], field, value))
    src = ["#include <stdio.h>", "#include <string.h>", "#define WOLLIX_IMPLEMENTATION",
           '#include "wollix.h"', '#include "wollix_editor.h"', "int main(void) {", "    int bad = 0;"]
    for doc, rline, typ, stem, field, expr in checks:
        src.append('#line %d "%s"' % (rline, doc))
        src.append("    { %s d = wlx_%s_opt_defaults(); __typeof__(d.%s) w = %s; "
                   "if (memcmp(&d.%s, &w, sizeof w) != 0) { printf(\"%s:%d: %s.%s holds another "
                   "value than %s\\n\"); bad++; } }"
                   % (typ, stem, field, expr, field, doc, rline, typ, field,
                      expr.replace("\\", "\\\\").replace('"', '\\"').replace("%", "%%")))
    src.append("    return bad != 0;\n}")
    d = tempfile.mkdtemp(prefix="wlx_docs_options_")
    c, exe = os.path.join(d, "options.c"), os.path.join(d, "options")
    open(c, "w").write("\n".join(src) + "\n")
    r = subprocess.run([CC, "-std=gnu11", "-w", "-I" + ROOT, "-o", exe, c, "-lm"],
                       capture_output=True, text=True, env=COMPILER_ENV)
    if r.returncode != 0:
        for diag in r.stderr.split("\n"):
            if " error: " in diag:
                report("options", diag + " (a Default cell that is not a value of its field)")
    else:
        run = subprocess.run([exe], capture_output=True, text=True)
        for out in run.stdout.split("\n"):
            if out:
                report("options", out)
    for name in os.listdir(d):
        os.unlink(os.path.join(d, name))
    os.rmdir(d)
    print("options: %d tables (%d resolved), %d defaults checked, %d prose, %d problems"
          % (len(tables), resolved, len(checks), prose, len(failures.get("options", []))))


# ============================================================================
# rules
# ============================================================================

RULE_TAGS = ("Z", "U", "U signed", "gap", "0 unset", "literal")
RULE_TAG = re.compile(r"(?://|/\*)\s*\[([^\]]+)\]")


def rule_of(tag):
    """(base rule, {struct: rule}) for a tag's text, or None when malformed."""
    parts = [p.strip() for p in tag.split(";")]
    if parts[0] not in RULE_TAGS:
        return None
    over = {}
    for p in parts[1:]:
        m = re.fullmatch(r"(.+) in (WLX_\w+_Opt)", p)
        if not m or m.group(1) not in RULE_TAGS:
            return None
        over[m.group(2)] = m.group(1)
    return parts[0], over


def decl_names(code):
    """The field names one line of a struct body or a FIELDS macro declares."""
    names = []
    for d in code.split(";"):
        if not d.strip() or re.fullmatch(r"\s*WLX_\w+_FIELDS\s*", d):
            continue
        ids = re.findall(r"[A-Za-z_]\w*", d)
        if ids:
            names.append(ids[-1])
    return names


def tagged_fields(lines, first, last, macro):
    """{name: (tag text or None, line number)} over lines[first:last]."""
    out = {}
    for k in range(first, last):
        line = lines[k]
        code = re.sub(r"/\*.*?\*/", "", line).split("//")[0]
        if macro:
            code = code.rstrip().rstrip("\\")
        elif code.strip().startswith("#"):
            continue
        m = RULE_TAG.search(line)
        for name in decl_names(code):
            out[name] = (m.group(1) if m else None, k + 1)
    return out


def check_rules():
    structs, nested = option_registry()
    decl = {}       # struct or group -> {field: (tag, line)}
    where = {}      # struct or group -> header path
    for h in ("wollix.h", "wollix_editor.h"):
        lines = read(h).split("\n")
        i = 0
        while i < len(lines):
            m = re.match(r"#define (WLX_\w+_FIELDS)\s*\\$", lines[i])
            if m:
                j = i + 1
                while lines[j].rstrip().endswith("\\"):
                    j += 1
                decl[m.group(1)] = tagged_fields(lines, i + 1, j + 1, True)
                where[m.group(1)] = h
                i = j
            elif re.match(r"typedef struct(?: \w+)? \{$", lines[i]):
                j = i + 1
                while not re.match(r"\} \w+;", lines[j]):
                    j += 1
                name = re.match(r"\} (\w+);", lines[j]).group(1)
                if name in structs:
                    decl[name] = tagged_fields(lines, i + 1, j, False)
                    where[name] = h
                i = j
            i += 1
    checks = []     # (struct, stem, field, rule, path, line)
    for typ, (stem, groups) in sorted(structs.items()):
        if typ not in decl:
            report("rules", "%s: no struct body found" % typ)
            continue
        fields = dict((f, (typ,) + v) for f, v in decl[typ].items())
        for g in sorted(groups):
            todo, seen = [g], set()
            while todo:
                grp = todo.pop()
                if grp in seen:
                    continue
                seen.add(grp)
                todo.extend(nested.get(grp, ()))
                for f, v in decl.get(grp, {}).items():
                    fields.setdefault(f, (grp,) + v)
        for f, (owner, tag, line) in sorted(fields.items()):
            if f == "from_defaults":
                continue
            loc = "%s:%d" % (where[owner], line)
            if tag is None:
                report("rules", "%s: %s.%s has no rule tag ([Z], [U], [U signed], [gap], "
                       "[0 unset] or [literal])" % (loc, typ, f))
                continue
            parsed = rule_of(tag)
            if parsed is None:
                report("rules", "%s: %s.%s: [%s] is not a rule tag" % (loc, typ, f, tag))
                continue
            rule = parsed[1].get(typ, parsed[0])
            if rule in ("U", "U signed", "Z", "gap"):
                checks.append((typ, stem, f, rule, loc))
    src = ["#include <stdio.h>", "#include <string.h>", "#define WOLLIX_IMPLEMENTATION",
           '#include "wollix.h"', '#include "wollix_editor.h"', "int main(void) {",
           "    static const unsigned char zero[256];", "    int bad = 0;"]
    for typ, stem, f, rule, loc in checks:
        if rule.startswith("U"):
            test = "__typeof__(d.%s) w = (__typeof__(d.%s))WLX_UNSET; " \
                   "int ok = memcmp(&d.%s, &w, sizeof w) == 0;" % (f, f, f)
            want = "WLX_UNSET"
        else:
            test = "int ok = memcmp(&d.%s, zero, sizeof d.%s) == 0;" % (f, f)
            want = "zero"
        src.append("    { %s d = wlx_%s_opt_defaults(); %s if (!ok) { printf(\"%s: %s.%s is [%s] "
                   "but its default is not %s\\n\"); bad++; } }"
                   % (typ, stem, test, loc, typ, f, rule, want))
    src.append("    return bad != 0;\n}")
    d = tempfile.mkdtemp(prefix="wlx_docs_rules_")
    c, exe = os.path.join(d, "rules.c"), os.path.join(d, "rules")
    open(c, "w").write("\n".join(src) + "\n")
    r = subprocess.run([CC, "-std=gnu11", "-w", "-I" + ROOT, "-o", exe, c, "-lm"],
                       capture_output=True, text=True, env=COMPILER_ENV)
    if r.returncode != 0:
        for diag in r.stderr.split("\n"):
            if " error: " in diag:
                report("rules", diag)
    else:
        run = subprocess.run([exe], capture_output=True, text=True)
        for out in run.stdout.split("\n"):
            if out:
                report("rules", out)
    for name in os.listdir(d):
        os.unlink(os.path.join(d, name))
    os.rmdir(d)
    print("rules: %d option structs, %d defaults held to their tag, %d problems"
          % (len(structs), len(checks), len(failures.get("rules", []))))


# ============================================================================
# identity
# ============================================================================

# What Wollix says it is, kept in one place: a change of wording is made
# here and at every site in the same commit, or the gate fails.
IDENTITY_TAGLINE = "Woven UI for C."
IDENTITY_SENTENCE = ("header-only, immediate-mode UI toolkit for C11 that includes a text "
                     "editor, with backends for Raylib, SDL3 and the web")
# (path, whether the site carries the tagline too)
IDENTITY_SITES = [
    ("README.md", True),
    ("wollix.h", True),
    ("docs/API_REFERENCE.md", False),
    ("ports/wollix/vcpkg.json", False),
    ("web/site/index.html", True),
    ("web/wollix_dashboard.html", True),
    ("web/wollix_wasm.html", True),
]
# Descriptions the project has retired. Only the changelog's history may
# still carry one. Each pattern is assembled from two parts so that this
# file does not match itself.
IDENTITY_RETIRED = [
    (re.compile("layout" + r"\s+library", re.I), "a retired description of the project"),
    (re.compile("woven" + r"\s+layouts", re.I), "the retired tagline"),
]
IDENTITY_EXEMPT = {"CHANGELOG.md"}


def flat(text):
    """One line of single-spaced text: a sentence wrapped across lines, or
    across the lines of a C block comment, reads as written."""
    return re.sub(r"\s+", " ", re.sub(r"(?m)^[ \t]*\*[ \t]?", "", text))


def check_identity():
    for path, has_tagline in IDENTITY_SITES:
        text = flat(read(path))
        if IDENTITY_SENTENCE not in text:
            report("identity", "%s: the identity sentence is missing or differs from IDENTITY_SENTENCE" % path)
        if has_tagline and IDENTITY_TAGLINE not in text:
            report("identity", "%s: the tagline is missing or differs from IDENTITY_TAGLINE" % path)

    r = subprocess.run(["git", "ls-files", "-z"], capture_output=True)
    if r.returncode != 0:
        report("identity", "git ls-files failed: %s" % r.stderr.decode(errors="replace").strip())
        print("identity: not run")
        return
    scanned = 0
    for f in r.stdout.decode().split("\0"):
        if not f or f in IDENTITY_EXEMPT:
            continue
        try:
            with open(f, "rb") as h:
                data = h.read()
        except OSError:
            continue
        if b"\0" in data:
            continue
        try:
            text = flat(data.decode("utf-8"))
        except UnicodeDecodeError:
            continue
        scanned += 1
        for pat, what in IDENTITY_RETIRED:
            m = pat.search(text)
            if m:
                report("identity", "%s: \"%s\" is %s" % (f, m.group(0), what))
    print("identity: %d sites, %d tracked text files, %d problems"
          % (len(IDENTITY_SITES), scanned, len(failures.get("identity", []))))


# ============================================================================
# site
# ============================================================================

SITE_PAGE = "web/site/index.html"
SITE_VERSION = re.compile(r"\b[vV]?(\d+\.\d+\.\d+)\b")
SITE_REPO_LINK = re.compile(r"https://github\.com/dberzins/wollix/(blob|tree)/main/([^\"'#?\s<]+)")


def site_sample(page):
    """The quick-start sample as a reader copies it: the text of the C pane,
    without the highlighting's tags."""
    m = re.search(r'<pre data-pane-id="c"><code>(.*?)</code></pre>', page, re.S)
    return None if m is None else html.unescape(re.sub(r"<[^>]+>", "", m.group(1)))


def check_site():
    page = read(SITE_PAGE)
    m = re.search(r'#define WOLLIX_VERSION "([^"]+)"', read("wollix.h"))
    want = m.group(1) if m else None
    # The icons' path data holds digit runs that read as versions.
    found = SITE_VERSION.findall(re.sub(r"<svg\b.*?</svg>", "", page, flags=re.S))
    if not found:
        report("site", "%s: names no version" % SITE_PAGE)
    for v in sorted(set(found)):
        if v != want:
            report("site", "%s: names version %s, WOLLIX_VERSION is %s" % (SITE_PAGE, v, want))

    sample = site_sample(page)
    if sample is None:
        report("site", "%s: no quick-start sample (<pre data-pane-id=\"c\">)" % SITE_PAGE)
    else:
        r = subprocess.run([CC, "--version"], capture_output=True, text=True)
        quiet = (["-Wno-initializer-overrides"] if "clang" in r.stdout
                 else ["-Wno-override-init", "-Wno-override-init-side-effects"])
        d = tempfile.mkdtemp(prefix="wlx_docs_site_")
        src, obj = os.path.join(d, "hello.c"), os.path.join(d, "hello.o")
        open(src, "w").write(sample)
        cmd = ([CC, "-std=c11", "-Wall", "-Wextra", "-Werror"] + quiet + ["-I" + ROOT]
               + [a for p in INCLUDES for a in ("-isystem", p)] + ["-c", src, "-o", obj])
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            report("site", "%s: the quick-start sample does not compile:\n%s" % (SITE_PAGE, r.stderr.strip()))
        for name in os.listdir(d):
            os.unlink(os.path.join(d, name))
        os.rmdir(d)

    r = subprocess.run(["git", "ls-files", "-z"], capture_output=True)
    links = SITE_REPO_LINK.findall(page)
    if r.returncode != 0:
        report("site", "git ls-files failed: %s" % r.stderr.decode(errors="replace").strip())
    else:
        tracked = set(r.stdout.decode().split("\0"))
        for kind, path in sorted(set(links)):
            path = path.rstrip("/")
            ok = path in tracked if kind == "blob" else any(f.startswith(path + "/") for f in tracked)
            if not ok:
                report("site", "%s: %s/main/%s names no tracked %s"
                       % (SITE_PAGE, kind, path, "file" if kind == "blob" else "directory"))
    print("site: %d versions (want %s), sample %s, %d repository links, %d problems"
          % (len(found), want, "missing" if sample is None else "compiled", len(set(links)),
             len(failures.get("site", []))))


# ============================================================================

def main():
    checks = [("blocks", check_blocks), ("examples", check_examples), ("pair", check_pair), ("anchors", check_anchors),
              ("names", check_names), ("records", check_records), ("registries", check_registries),
              ("options", check_options), ("rules", check_rules), ("identity", check_identity),
              ("site", check_site)]
    only = sys.argv[1:]
    for name, fn in checks:
        if only and name not in only:
            continue
        fn()
    if failures:
        print("docs-check: FAILED (%s)" % ", ".join("%s %d" % (k, len(v)) for k, v in failures.items()))
        return 1
    print("docs-check: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
