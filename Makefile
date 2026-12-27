CC = clang
# -Werror=switch turns a WLX enum member missing from a no-default switch
# (the key and cursor maps' completeness tripwire) into a build failure.
# -Wundef catches a value-tested #if placed before its macro's definition,
# which would otherwise compile the guarded block out silently.
BASE_CFLAGS = -Wall -Wextra -Wundef -Werror=switch -std=c11 -ggdb

ifeq ($(findstring gcc,$(notdir $(CC))),gcc)
BASE_CFLAGS += -Wno-override-init -Wno-override-init-side-effects
DEFAULTS_ONCE_FLAGS = -Werror=override-init
else
BASE_CFLAGS += -Wno-initializer-overrides
DEFAULTS_ONCE_FLAGS = -Werror=initializer-overrides
endif

# The C++ gate's compiler follows CC unless CXX comes from the environment
# or the command line: a CC that names clang picks clang++, anything else
# (gcc, cc, a versioned gcc) picks g++, so the CI matrix covers both front
# ends. Its flags are independent of BASE_CFLAGS on purpose: a BASE_CFLAGS
# override (the warnings-as-errors job) must not leak -std=c11 into a C++
# compile. -Wno-missing-field-initializers covers the C mock backend's {0}
# initialisers, which -Wextra flags under C++; the public halves of the
# headers are held to -Wall -Wextra -Werror.
ifeq ($(origin CXX),default)
ifeq ($(findstring clang,$(notdir $(CC))),clang)
CXX = clang++
else
CXX = g++
endif
endif
CXX_GATE_FLAGS = -std=c++11 -pedantic-errors -Wall -Wextra -Wundef -Werror -Wno-missing-field-initializers

CFLAGS = $(BASE_CFLAGS) -DWLX_DEBUG
INCLUDES = -I. -I$(HOME)/opt/raylib/include
LIBS = -L$(HOME)/opt/raylib/lib -lraylib -lGL -lm -ldl -lpthread -lrt -lX11

SDL3_CFLAGS = $(BASE_CFLAGS)
SDL3_INCLUDES = -I. -I$(HOME)/opt/sdl3/include -I$(HOME)/opt/sdl3_ttf/include
SDL3_LDFLAGS = -L$(HOME)/opt/sdl3/lib -Wl,-rpath,$(HOME)/opt/sdl3/lib -L$(HOME)/opt/sdl3_ttf/lib -Wl,-rpath,$(HOME)/opt/sdl3_ttf/lib
SDL3_LIBS = -lSDL3 -lSDL3_ttf -lm

WASM_CC = clang
WASM_SRC_DIR = web
WASM_SITE_DIR = dist/wasm-demo
# wasm32 is the one build where size_t is 32 bits, so narrowing a 64-bit id
# into a size_t is lossy only here: that class fails the build. The warning
# flags precede -Wno-initializer-overrides, which -Wextra would otherwise
# turn back on. The demos' native-only helpers are unused in this build.
WASM_BARE_CFLAGS = --target=wasm32-unknown-unknown -nostdlib -nostdinc \
	-Wall -Wextra -Wundef -Wno-unused-function -Werror=shorten-64-to-32 -Wno-initializer-overrides \
	-isystem $(WASM_SRC_DIR)/libc -isystem $(shell $(WASM_CC) -print-resource-dir)/include \
    -O2 -DNDEBUG -I. \
    -Wl,--no-entry \
    -Wl,--export=wlx_wasm_init \
    -Wl,--export=wlx_wasm_frame \
    -Wl,--export=wlx_wasm_pool_stats \
    -Wl,--export=wlx_wasm_input_state \
    -Wl,--export=memory \
    -Wl,--allow-undefined

DEMO_DIR = demos
GALLERY_PERF_HEADER = $(DEMO_DIR)/gallery_perf.h
DASHBOARD_DIR = $(DEMO_DIR)/dashboard
DASHBOARD_BIN = $(DASHBOARD_DIR)/dashboard
DASHBOARD_SDL3_BIN = $(DASHBOARD_DIR)/dashboard_sdl3
DASHBOARD_PERF_BIN = $(DASHBOARD_DIR)/dashboard_perf
DASHBOARD_HEADERS = $(wildcard $(DASHBOARD_DIR)/*.h)
# The published site (dist/wasm-demo, the GitHub Pages artifact) has the front
# page at its root and the dashboard under dashboard/; the gallery builds into
# its own dir first and is copied under gallery/ by pages-site.
DASHBOARD_SITE_DIR = $(WASM_SITE_DIR)/dashboard
SITE_SRC_DIR = $(WASM_SRC_DIR)/site
GALLERY_WASM_SITE_DIR = dist/gallery-demo
RAYLIB_DEMOS = layout button button_image label_image text checkbox checkbox_tex image input scroll_panel slider demo widget_size variable_slots nest2_panel nested_panel grid grid_auto flex_demo minmax_demo theme_demo font_demo opacity_demo border_demo disabled_demo gallery editor popup frame_request custom_widget game_menu
SDL3_DEMOS = sdl3_demo gallery_sdl3
PERF_DEMOS = gallery_perf gallery_sdl3_perf
DEMO_NAMES = $(RAYLIB_DEMOS) $(SDL3_DEMOS)
TARGETS = $(addprefix $(DEMO_DIR)/,$(DEMO_NAMES))
PERF_TARGETS = $(addprefix $(DEMO_DIR)/,$(PERF_DEMOS))
DEFAULT_TARGETS = $(addprefix $(DEMO_DIR)/,$(RAYLIB_DEMOS))
DASHBOARD_SITE_TARGETS = $(DASHBOARD_SITE_DIR)/dashboard.wasm $(DASHBOARD_SITE_DIR)/index.html $(DASHBOARD_SITE_DIR)/wollix_wasm.js $(DASHBOARD_SITE_DIR)/wollix_wasm_tint_tests.js $(DASHBOARD_SITE_DIR)/og-image.png
# The front page's files, copied as they are from web/site/.
SITE_COPIED_TARGETS = $(addprefix $(WASM_SITE_DIR)/,index.html 404.html favicon.svg apple-touch-icon.png) \
	$(patsubst $(SITE_SRC_DIR)/%,$(WASM_SITE_DIR)/%,$(wildcard $(SITE_SRC_DIR)/fonts/*))
SITE_ROOT_TARGETS = $(SITE_COPIED_TARGETS) $(WASM_SITE_DIR)/sitemap.xml $(WASM_SITE_DIR)/robots.txt $(WASM_SITE_DIR)/og-image.png \
	$(WASM_SITE_DIR)/posters/dashboard.png $(WASM_SITE_DIR)/posters/gallery.png
GALLERY_WASM_SITE_TARGETS = $(GALLERY_WASM_SITE_DIR)/gallery.wasm $(GALLERY_WASM_SITE_DIR)/index.html $(GALLERY_WASM_SITE_DIR)/wollix_wasm.js $(GALLERY_WASM_SITE_DIR)/wollix_wasm_tint_tests.js $(GALLERY_WASM_SITE_DIR)/og-image.png

.PHONY: all clean debug release help test test-single-pass test-sdl3 test-raylib check-sdl3-ndebug docs-check perf-test test-asan test-demos wasm-bare wasm-site gallery-wasm-site pages-site web-check dashboard dashboard_sdl3 dashboard_perf dashboard-wasm-site $(DEMO_NAMES) $(PERF_DEMOS)

# The dashboard is the primary showcase, so the default build includes it. It
# keeps its own -DWLX_PERF recipe ($(DASHBOARD_BIN)) rather than joining the
# generic RAYLIB_DEMOS rule.
all: $(DEFAULT_TARGETS) $(DASHBOARD_BIN)

$(DEMO_NAMES): %: $(DEMO_DIR)/%

$(PERF_DEMOS): %: $(DEMO_DIR)/%

$(DEMO_DIR):
	mkdir -p $@

$(DEMO_DIR)/gallery: $(DEMO_DIR)/gallery.c $(GALLERY_PERF_HEADER) wollix.h wollix_editor.h wollix_raylib.h | $(DEMO_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< $(LIBS)

# The dashboard ships with WLX_PERF so the Overview's draw-call / wollix-memory
# metrics are real on every backend; frame time comes from the backend timer.
dashboard: $(DASHBOARD_BIN)

$(DASHBOARD_BIN): $(DASHBOARD_DIR)/dashboard.c $(DASHBOARD_HEADERS) wollix.h wollix_editor.h wollix_raylib.h | $(DEMO_DIR)
	$(CC) $(CFLAGS) -DWLX_PERF $(INCLUDES) -o $@ $< $(LIBS)

dashboard_sdl3: $(DASHBOARD_SDL3_BIN)

$(DASHBOARD_SDL3_BIN): $(DASHBOARD_DIR)/dashboard.c $(DASHBOARD_HEADERS) wollix.h wollix_editor.h wollix_sdl3.h | $(DEMO_DIR)
	$(CC) $(SDL3_CFLAGS) $(SDL3_INCLUDES) -DWLX_PERF -DWLX_DASHBOARD_SDL3 -o $@ $< $(SDL3_LDFLAGS) $(SDL3_LIBS)

# Non-debug perf build (no WLX_DEBUG) of the raylib dashboard.
dashboard_perf: $(DASHBOARD_PERF_BIN)

$(DASHBOARD_PERF_BIN): $(DASHBOARD_DIR)/dashboard.c $(DASHBOARD_HEADERS) wollix.h wollix_editor.h wollix_raylib.h | $(DEMO_DIR)
	$(CC) $(BASE_CFLAGS) -DWLX_PERF $(INCLUDES) -o $@ $< $(LIBS)

$(DEMO_DIR)/%: $(DEMO_DIR)/%.c wollix.h wollix_editor.h wollix_raylib.h | $(DEMO_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< $(LIBS)

$(DEMO_DIR)/sdl3_demo: $(DEMO_DIR)/sdl3_demo.c wollix.h wollix_sdl3.h | $(DEMO_DIR)
	$(CC) $(SDL3_CFLAGS) $(SDL3_INCLUDES) -o $@ $< $(SDL3_LDFLAGS) $(SDL3_LIBS)

$(DEMO_DIR)/gallery_sdl3: $(DEMO_DIR)/gallery.c $(GALLERY_PERF_HEADER) wollix.h wollix_editor.h wollix_sdl3.h | $(DEMO_DIR)
	$(CC) $(SDL3_CFLAGS) $(SDL3_INCLUDES) -DWLX_GALLERY_SDL3 -o $@ $< $(SDL3_LDFLAGS) $(SDL3_LIBS)

$(DEMO_DIR)/gallery_perf: $(DEMO_DIR)/gallery.c $(GALLERY_PERF_HEADER) wollix.h wollix_editor.h wollix_raylib.h | $(DEMO_DIR)
	$(CC) $(BASE_CFLAGS) -DWLX_PERF $(INCLUDES) -o $@ $< $(LIBS)

$(DEMO_DIR)/gallery_sdl3_perf: $(DEMO_DIR)/gallery.c $(GALLERY_PERF_HEADER) wollix.h wollix_editor.h wollix_sdl3.h | $(DEMO_DIR)
	$(CC) $(SDL3_CFLAGS) $(SDL3_INCLUDES) -DWLX_PERF -DWLX_GALLERY_SDL3 -o $@ $< $(SDL3_LDFLAGS) $(SDL3_LIBS)

# ── Bare WASM ────────────────────────────────────────────────────────────────
# The dashboard -- the canonical cross-backend showcase -- packages into the
# published site's dashboard/ dir. dashboard-wasm-site is a back-compatible
# alias. The gallery keeps building into its own coexisting site.
wasm-bare: wasm-site

wasm-site: $(DASHBOARD_SITE_TARGETS)

dashboard-wasm-site: wasm-site

$(WASM_SITE_DIR) $(DASHBOARD_SITE_DIR):
	mkdir -p $@

# WLX_WASM_PERF_TIMESTAMP gives the perf frame the host's clock (the
# perf_now_ns import), so the dashboard's frame cost is a figure here too.
$(DASHBOARD_SITE_DIR)/dashboard.wasm: $(DASHBOARD_DIR)/dashboard.c $(DASHBOARD_HEADERS) $(WASM_SRC_DIR)/wlx_libc_shim.c $(WASM_SRC_DIR)/wlx_libc_shim.h wollix.h wollix_editor.h wollix_wasm.h | $(DASHBOARD_SITE_DIR)
	$(WASM_CC) $(WASM_BARE_CFLAGS) -DWLX_PERF -DWLX_WASM_PERF_TIMESTAMP -DWLX_DASHBOARD_WASM -o $@ $(DASHBOARD_DIR)/dashboard.c $(WASM_SRC_DIR)/wlx_libc_shim.c

$(DASHBOARD_SITE_DIR)/index.html: $(WASM_SRC_DIR)/wollix_dashboard.html | $(DASHBOARD_SITE_DIR)
	cp $< $@

# For link previews: each page's og:image names its README screenshot.
$(DASHBOARD_SITE_DIR)/og-image.png: $(DASHBOARD_DIR)/dashboard.png | $(DASHBOARD_SITE_DIR)
	cp $< $@

$(DASHBOARD_SITE_DIR)/wollix_wasm.js: $(WASM_SRC_DIR)/wollix_wasm.js | $(DASHBOARD_SITE_DIR)
	cp $< $@

$(DASHBOARD_SITE_DIR)/wollix_wasm_tint_tests.js: $(WASM_SRC_DIR)/wollix_wasm_tint_tests.js | $(DASHBOARD_SITE_DIR)
	cp $< $@

# ── The front page, at the site's root ───────────────────────────────────────
# Hand-written HTML with its fonts and icons under web/site/, copied as they
# are. The demo posters are the README screenshots; the sitemap and robots.txt
# point search engines at the published pages.
$(SITE_COPIED_TARGETS): $(WASM_SITE_DIR)/%: $(SITE_SRC_DIR)/%
	mkdir -p $(dir $@)
	cp $< $@

$(WASM_SITE_DIR)/sitemap.xml: $(WASM_SRC_DIR)/sitemap.xml | $(WASM_SITE_DIR)
	cp $< $@

$(WASM_SITE_DIR)/robots.txt: $(WASM_SRC_DIR)/robots.txt | $(WASM_SITE_DIR)
	cp $< $@

$(WASM_SITE_DIR)/og-image.png: $(DASHBOARD_DIR)/dashboard.png | $(WASM_SITE_DIR)
	cp $< $@

$(WASM_SITE_DIR)/posters/dashboard.png: $(DASHBOARD_DIR)/dashboard.png
	mkdir -p $(dir $@)
	cp $< $@

$(WASM_SITE_DIR)/posters/gallery.png: $(DEMO_DIR)/gallery.png
	mkdir -p $(dir $@)
	cp $< $@

# ── Gallery bare WASM site (coexistence; no longer the public showcase) ────────
gallery-wasm-site: $(GALLERY_WASM_SITE_TARGETS)

$(GALLERY_WASM_SITE_DIR):
	mkdir -p $@

$(GALLERY_WASM_SITE_DIR)/gallery.wasm: $(DEMO_DIR)/gallery.c $(GALLERY_PERF_HEADER) $(WASM_SRC_DIR)/wlx_libc_shim.c $(WASM_SRC_DIR)/wlx_libc_shim.h wollix.h wollix_editor.h wollix_wasm.h | $(GALLERY_WASM_SITE_DIR)
	$(WASM_CC) $(WASM_BARE_CFLAGS) -DWLX_GALLERY_WASM -o $@ demos/gallery.c $(WASM_SRC_DIR)/wlx_libc_shim.c

$(GALLERY_WASM_SITE_DIR)/index.html: $(WASM_SRC_DIR)/wollix_wasm.html | $(GALLERY_WASM_SITE_DIR)
	cp $< $@

$(GALLERY_WASM_SITE_DIR)/og-image.png: $(DEMO_DIR)/gallery.png | $(GALLERY_WASM_SITE_DIR)
	cp $< $@

$(GALLERY_WASM_SITE_DIR)/wollix_wasm.js: $(WASM_SRC_DIR)/wollix_wasm.js | $(GALLERY_WASM_SITE_DIR)
	cp $< $@

$(GALLERY_WASM_SITE_DIR)/wollix_wasm_tint_tests.js: $(WASM_SRC_DIR)/wollix_wasm_tint_tests.js | $(GALLERY_WASM_SITE_DIR)
	cp $< $@

# ── Combined GitHub Pages tree ────────────────────────────────────────────────
# The published site serves the front page at the root, the dashboard under
# /dashboard/ and the gallery under /gallery/. Both bare-WASM sites build into
# their own dirs first; the gallery's files are then copied under the root. All
# asset references are relative, so each demo works under its subpath unchanged.
# This is the target the GitHub Pages workflow deploys. A tree built before the
# dashboard moved under dashboard/ still holds its files at the root; they are
# removed, so a local tree matches one built from clean.
# The packaged modules must import exactly what the host provides: env
# abort and puts (puts carries diagnostics to the console), and every wlx
# import from the host's table.
pages-site: wasm-site gallery-wasm-site $(SITE_ROOT_TARGETS)
	rm -f $(WASM_SITE_DIR)/dashboard.wasm $(WASM_SITE_DIR)/wollix_wasm.js $(WASM_SITE_DIR)/wollix_wasm_tint_tests.js
	mkdir -p $(WASM_SITE_DIR)/gallery
	cp $(GALLERY_WASM_SITE_DIR)/gallery.wasm \
	   $(GALLERY_WASM_SITE_DIR)/index.html \
	   $(GALLERY_WASM_SITE_DIR)/wollix_wasm.js \
	   $(GALLERY_WASM_SITE_DIR)/wollix_wasm_tint_tests.js \
	   $(GALLERY_WASM_SITE_DIR)/og-image.png \
	   $(WASM_SITE_DIR)/gallery/
	node $(WASM_SRC_DIR)/check_wasm_imports.mjs $(WASM_SRC_DIR)/wollix_wasm.js \
	   $(DASHBOARD_SITE_DIR)/dashboard.wasm $(WASM_SITE_DIR)/gallery/gallery.wasm

# ── Browser check of the web host's text measuring (opt-in) ──────────────────
# Builds a check module with the published modules' flags and runs it in
# headless Chrome (and Firefox, when installed) through tools/web_check.py.
# Needs a local browser, so it is not part of `make test` or CI; its
# comparison of the host's tables with the C side needs none, and `make test`
# runs that part alone (--host-tables).
WEB_CHECK_DIR = dist/web-check

$(WEB_CHECK_DIR):
	mkdir -p $@

$(WEB_CHECK_DIR)/text_check.wasm: $(WASM_SRC_DIR)/checks/text_check.c $(WASM_SRC_DIR)/wlx_libc_shim.c $(WASM_SRC_DIR)/wlx_libc_shim.h wollix.h wollix_editor.h wollix_wasm.h | $(WEB_CHECK_DIR)
	$(WASM_CC) $(WASM_BARE_CFLAGS) -o $@ $(WASM_SRC_DIR)/checks/text_check.c $(WASM_SRC_DIR)/wlx_libc_shim.c

# The same module with the measurement cache compiled out: accuracy only.
$(WEB_CHECK_DIR)/text_check_nocache.wasm: $(WASM_SRC_DIR)/checks/text_check.c $(WASM_SRC_DIR)/wlx_libc_shim.c $(WASM_SRC_DIR)/wlx_libc_shim.h wollix.h wollix_editor.h wollix_wasm.h | $(WEB_CHECK_DIR)
	$(WASM_CC) $(WASM_BARE_CFLAGS) -DWLX_WASM_TEXT_CACHE_CAP=0 -o $@ $(WASM_SRC_DIR)/checks/text_check.c $(WASM_SRC_DIR)/wlx_libc_shim.c

# The published modules are checked too: a module that loads no font and names no
# shortcut must not import the host functions for them.
web-check: $(WEB_CHECK_DIR)/text_check.wasm $(WEB_CHECK_DIR)/text_check_nocache.wasm $(DASHBOARD_SITE_DIR)/dashboard.wasm $(GALLERY_WASM_SITE_DIR)/gallery.wasm
	node $(WASM_SRC_DIR)/check_wasm_imports.mjs $(WASM_SRC_DIR)/wollix_wasm.js $(WEB_CHECK_DIR)/text_check.wasm $(WEB_CHECK_DIR)/text_check_nocache.wasm
	python3 tools/web_check.py --module $(WEB_CHECK_DIR)/text_check.wasm --module-nocache $(WEB_CHECK_DIR)/text_check_nocache.wasm \
	   --published $(DASHBOARD_SITE_DIR)/dashboard.wasm,$(GALLERY_WASM_SITE_DIR)/gallery.wasm

debug: CFLAGS += -DDEBUG -O0
debug: layout

release: CFLAGS += -DNDEBUG -O3
release: layout

# ── Tests ────────────────────────────────────────────────────────────────────
TEST_DIR = tests
# The programs that build as their own translation unit, each under its own
# flags or overrides; every other tests/*.c is included by the runner.
SOLO_DIR = $(TEST_DIR)/standalone
TEST_BIN = $(TEST_DIR)/test_runner
SINGLE_PASS_BIN = $(SOLO_DIR)/test_single_pass
HARD_ASSERT_BIN = $(SOLO_DIR)/test_hard_assert
CONFIG_OVERRIDE_BIN = $(SOLO_DIR)/test_config_override
OFFSET_STACK_OVERRIDE_BIN = $(SOLO_DIR)/test_offset_stack_override
UNDO_DISABLED_BIN = $(SOLO_DIR)/test_undo_disabled
WRAP_PIECES_BIN = $(SOLO_DIR)/test_wrap_pieces
FRAME_CHECK_BIN = $(SOLO_DIR)/test_frame_check
DEFAULTS_ONCE_BIN = $(SOLO_DIR)/test_defaults_once
CPP_PATH_BIN = $(SOLO_DIR)/test_cpp_path
TEST_SDL3_BIN = $(SOLO_DIR)/test_adapter_sdl3
TEST_RAYLIB_BIN = $(SOLO_DIR)/test_adapter_raylib

# One list, mirrored by the CMake test list in CMakeLists.txt: a binary added
# here is added there in the same commit, and vice versa.
test: $(TEST_BIN) $(SINGLE_PASS_BIN) $(HARD_ASSERT_BIN) $(CONFIG_OVERRIDE_BIN) $(OFFSET_STACK_OVERRIDE_BIN) $(UNDO_DISABLED_BIN) $(WRAP_PIECES_BIN) $(FRAME_CHECK_BIN) $(DEFAULTS_ONCE_BIN) $(CPP_PATH_BIN)
	./$(TEST_BIN)
	./$(SINGLE_PASS_BIN)
	./$(HARD_ASSERT_BIN)
	./$(CONFIG_OVERRIDE_BIN)
	./$(OFFSET_STACK_OVERRIDE_BIN)
	./$(UNDO_DISABLED_BIN)
	./$(WRAP_PIECES_BIN)
	./$(FRAME_CHECK_BIN)
	./$(DEFAULTS_ONCE_BIN)
	./$(CPP_PATH_BIN)
	node --test $(TEST_DIR)/web_host.test.mjs
	python3 tools/web_check.py --host-tables

$(TEST_BIN): $(TEST_DIR)/test_main.c $(wildcard $(TEST_DIR)/*.c) $(wildcard $(TEST_DIR)/*.h) $(wildcard $(TEST_DIR)/fixtures/*.h) $(DASHBOARD_HEADERS) wollix.h wollix_editor.h wollix_wasm.h
	$(CC) $(BASE_CFLAGS) -I. -o $@ $(TEST_DIR)/test_main.c $(TEST_DIR)/test_second_tu.c -lm

# Opt-out path: redistribution disabled via WLX_SLOT_SINGLE_PASS_CLAMP. Built as
# its own translation unit so the default suite keeps redistribution on.
test-single-pass: $(SINGLE_PASS_BIN)
	./$(SINGLE_PASS_BIN)

$(SINGLE_PASS_BIN): $(SOLO_DIR)/test_single_pass.c wollix.h
	$(CC) $(BASE_CFLAGS) -DWLX_SLOT_SINGLE_PASS_CLAMP -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_single_pass.c -lm

# Release-build guard coverage: WLX_HARD_ASSERT must fire with NDEBUG defined,
# while plain assert() compiles out. Built as its own translation unit.
$(HARD_ASSERT_BIN): $(SOLO_DIR)/test_hard_assert.c $(TEST_DIR)/tests.h $(TEST_DIR)/test_mock_backend.h wollix.h wollix_editor.h
	$(CC) $(BASE_CFLAGS) -DNDEBUG -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_hard_assert.c -lm

# The documented limit macros must honor a pre-include user definition. Built
# as its own translation unit; the overrides live in the test source itself.
$(CONFIG_OVERRIDE_BIN): $(SOLO_DIR)/test_config_override.c wollix.h
	$(CC) $(BASE_CFLAGS) -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_config_override.c -lm

# A CONTENT layout under a lowered WLX_OFFSET_STACK_LIMIT takes its solver
# block from the byte scratch that holds its sizes copy. Built as its own
# translation unit with the override in the test source itself.
$(OFFSET_STACK_OVERRIDE_BIN): $(SOLO_DIR)/test_offset_stack_override.c $(TEST_DIR)/test_mock_backend.h wollix.h
	$(CC) $(BASE_CFLAGS) -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_offset_stack_override.c -lm

# The undo journal compiles out at WLX_TEXT_UNDO_ENTRIES 0: the text widgets
# build and edit without history and the undo chords are inert. Built as its
# own translation unit with the override in the test source itself.
$(UNDO_DISABLED_BIN): $(SOLO_DIR)/test_undo_disabled.c $(TEST_DIR)/test_mock_backend.h wollix.h wollix_editor.h
	$(CC) $(BASE_CFLAGS) -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_undo_disabled.c -lm

# A wrapped editor with pieces of 200 bytes instead of 3,072: random documents
# then have many piece ends. Built as its own translation unit for the define.
$(WRAP_PIECES_BIN): $(SOLO_DIR)/test_wrap_pieces.c $(TEST_DIR)/tests.h $(TEST_DIR)/test_mock_backend.h wollix.h wollix_editor.h
	$(CC) $(BASE_CFLAGS) -DWLX_EDITOR_WRAP_PIECE_BYTES=200 -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_wrap_pieces.c -lm

# WLX_FRAME_CHECK: the core reports a frame that drew something new although
# no input arrived and no frame request was due. Built as its own translation
# unit with the switch and a capturing print sink in the test source itself.
$(FRAME_CHECK_BIN): $(SOLO_DIR)/test_frame_check.c $(TEST_DIR)/test_mock_backend.h wollix.h
	$(CC) $(BASE_CFLAGS) -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_frame_check.c -lm

# Every option default macro sets each designator once, and every option
# struct has a wlx_*_opt_defaults function: the declaration TU is built with
# the initializer-override warning promoted to an error (the inverse of
# BASE_CFLAGS); the implementation TU keeps the normal flags.
$(DEFAULTS_ONCE_BIN): $(SOLO_DIR)/test_defaults_once.c $(SOLO_DIR)/test_defaults_once_impl.c $(TEST_DIR)/option_structs.h wollix.h wollix_editor.h
	$(CC) $(BASE_CFLAGS) $(DEFAULTS_ONCE_FLAGS) -I. -I$(TEST_DIR) -c -o $(SOLO_DIR)/test_defaults_once.o $(SOLO_DIR)/test_defaults_once.c
	$(CC) $(BASE_CFLAGS) -I. -I$(TEST_DIR) -c -o $(SOLO_DIR)/test_defaults_once_impl.o $(SOLO_DIR)/test_defaults_once_impl.c
	$(CC) -o $@ $(SOLO_DIR)/test_defaults_once.o $(SOLO_DIR)/test_defaults_once_impl.o -lm
	rm -f $(SOLO_DIR)/test_defaults_once.o $(SOLO_DIR)/test_defaults_once_impl.o

# The documented C++ path: a C++11 caller TU over the public halves of the
# headers and the mock backend, linked against the implementation compiled
# as C11 in its own TU (the defaults-once implementation TU, reused as is).
$(CPP_PATH_BIN): $(SOLO_DIR)/test_cpp_path.cpp $(SOLO_DIR)/test_defaults_once_impl.c $(TEST_DIR)/test_mock_backend.h $(TEST_DIR)/option_structs.h wollix.h wollix_editor.h
	$(CXX) $(CXX_GATE_FLAGS) -I. -I$(TEST_DIR) -c -o $(SOLO_DIR)/test_cpp_path.o $(SOLO_DIR)/test_cpp_path.cpp
	$(CC) $(BASE_CFLAGS) -I. -I$(TEST_DIR) -c -o $(SOLO_DIR)/test_cpp_path_impl.o $(SOLO_DIR)/test_defaults_once_impl.c
	$(CXX) -o $@ $(SOLO_DIR)/test_cpp_path.o $(SOLO_DIR)/test_cpp_path_impl.o -lm
	rm -f $(SOLO_DIR)/test_cpp_path.o $(SOLO_DIR)/test_cpp_path_impl.o

PERF_TEST_BIN = $(TEST_DIR)/test_runner_perf

# The SDL3 adapter headless (offscreen video driver, software renderer;
# the binary sets both through SDL hints). Not part of `test`: SDL3 is an
# optional dependency.
test-sdl3: $(TEST_SDL3_BIN)
	./$(TEST_SDL3_BIN)

$(TEST_SDL3_BIN): $(SOLO_DIR)/test_adapter_sdl3.c $(TEST_DIR)/tests.h wollix.h wollix_sdl3.h
	$(CC) $(SDL3_CFLAGS) $(SDL3_INCLUDES) -I$(TEST_DIR) -o $@ $< $(SDL3_LDFLAGS) $(SDL3_LIBS)

# The Raylib adapter's input path and wait helper against a scripted
# stand-in for the Raylib functions they call: compiled with raylib.h,
# linked without Raylib, no window. Not part of `test`: Raylib is an
# optional dependency.
test-raylib: $(TEST_RAYLIB_BIN)
	./$(TEST_RAYLIB_BIN)

$(TEST_RAYLIB_BIN): $(SOLO_DIR)/test_adapter_raylib.c $(TEST_DIR)/tests.h $(TEST_DIR)/test_mock_backend.h $(TEST_DIR)/fixtures/example_raylib_font.h wollix.h wollix_raylib.h
	$(CC) $(BASE_CFLAGS) $(INCLUDES) -I$(TEST_DIR) -o $@ $< -lm

# The SDL3 translation units compiled once as a release build makes them:
# NDEBUG (the adapters' asserts compiled out), -O2 (some warnings need the
# optimiser's flow analysis), warnings as errors. Compile only. Both SDL_ttf
# legs of CI run it, so the font-variant path is checked on and off.
SDL3_NDEBUG_FLAGS = $(filter-out -ggdb,$(BASE_CFLAGS)) -DNDEBUG -O2 -Werror

check-sdl3-ndebug:
	$(CC) $(SDL3_NDEBUG_FLAGS) $(SDL3_INCLUDES) -c -o /dev/null $(DEMO_DIR)/sdl3_demo.c
	$(CC) $(SDL3_NDEBUG_FLAGS) $(SDL3_INCLUDES) -DWLX_GALLERY_SDL3 -c -o /dev/null $(DEMO_DIR)/gallery.c
	$(CC) $(SDL3_NDEBUG_FLAGS) $(SDL3_INCLUDES) -DWLX_PERF -DWLX_DASHBOARD_SDL3 -c -o /dev/null $(DASHBOARD_DIR)/dashboard.c
	$(CC) $(SDL3_NDEBUG_FLAGS) $(SDL3_INCLUDES) -I$(TEST_DIR) -c -o /dev/null $(SOLO_DIR)/test_adapter_sdl3.c

perf-test: $(PERF_TEST_BIN)
	./$(PERF_TEST_BIN)

# The documentation gate (tools/docs_check.py): every C and C++ example in
# README.md and docs/ compiles against the headers, README's C/C++ pair
# links, anchors resolve, every wlx_/WLX_ name the docs use exists, no
# tracked file cites an unpublished record, the option and short-name
# registries agree, every option table's defaults match its struct, and the
# tagline and identity sentence read the same at every site that states
# them. Needs gcc, g++, Raylib (the pair links against it) and
# the SDL3 and SDL3_ttf headers; DOCS_INCLUDES lists the backend include
# directories.
DOCS_INCLUDES ?= $(HOME)/opt/raylib/include $(HOME)/opt/sdl3/include $(HOME)/opt/sdl3_ttf/include

docs-check:
	DOCS_INCLUDES="$(DOCS_INCLUDES)" DOCS_LINK="$(LIBS)" python3 tools/docs_check.py

$(PERF_TEST_BIN): $(TEST_DIR)/test_main.c $(wildcard $(TEST_DIR)/*.c) $(wildcard $(TEST_DIR)/*.h) $(wildcard $(TEST_DIR)/fixtures/*.h) $(DASHBOARD_HEADERS) wollix.h wollix_editor.h wollix_wasm.h
	$(CC) $(BASE_CFLAGS) -DWLX_PERF -I. -o $@ $(TEST_DIR)/test_main.c $(TEST_DIR)/test_second_tu.c -lm

# Sanitizer gate: the runner under ASan + UBSan with leak detection on. LSan
# is off by default on some hosts, so the option is spelled out; hosts whose
# runtime has no LeakSanitizer (Apple Silicon macOS) pass ASAN_DETECT_LEAKS=0
# and keep the address and undefined-behaviour checks. The runner alone is
# the gate; test_hard_assert longjmps out of asserts by design. Undefined
# behaviour halts the run, so a UB defect fails the gate instead of printing
# a runtime error the run then passes.
TEST_ASAN_BIN = $(TEST_DIR)/test_runner_asan
WRAP_PIECES_ASAN_BIN = $(SOLO_DIR)/test_wrap_pieces_asan
SANITIZE_FLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer
ASAN_DETECT_LEAKS ?= 1

test-asan: $(TEST_ASAN_BIN) $(WRAP_PIECES_ASAN_BIN)
	ASAN_OPTIONS=detect_leaks=$(ASAN_DETECT_LEAKS) UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./$(TEST_ASAN_BIN)
	ASAN_OPTIONS=detect_leaks=$(ASAN_DETECT_LEAKS) UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./$(WRAP_PIECES_ASAN_BIN)

$(TEST_ASAN_BIN): $(TEST_DIR)/test_main.c $(wildcard $(TEST_DIR)/*.c) $(wildcard $(TEST_DIR)/*.h) $(wildcard $(TEST_DIR)/fixtures/*.h) $(DASHBOARD_HEADERS) wollix.h wollix_editor.h wollix_wasm.h
	$(CC) $(BASE_CFLAGS) $(SANITIZE_FLAGS) -I. -o $@ $(TEST_DIR)/test_main.c $(TEST_DIR)/test_second_tu.c -lm

# The random use of long wrapped lines is the widest walk over offsets there is,
# so it runs under the sanitizers too.
$(WRAP_PIECES_ASAN_BIN): $(SOLO_DIR)/test_wrap_pieces.c $(TEST_DIR)/tests.h $(TEST_DIR)/test_mock_backend.h wollix.h wollix_editor.h
	$(CC) $(BASE_CFLAGS) $(SANITIZE_FLAGS) -DWLX_EDITOR_WRAP_PIECE_BYTES=200 -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/test_wrap_pieces.c -lm

# Editor perf gate: frame cost flat with document size (100 KB vs 10 MB),
# idle frames free of O(document) work. Optimized build, headless (mock
# backend), structural bounds enforced by the binary's exit code.
PERF_EDITOR_BIN = $(SOLO_DIR)/perf_editor

perf-editor: $(PERF_EDITOR_BIN)
	./$(PERF_EDITOR_BIN)

$(PERF_EDITOR_BIN): $(SOLO_DIR)/perf_editor.c $(TEST_DIR)/test_mock_backend.h wollix.h wollix_editor.h
	$(CC) $(BASE_CFLAGS) -O2 -I. -I$(TEST_DIR) -o $@ $(SOLO_DIR)/perf_editor.c -lm

test-demos: $(DEFAULT_TARGETS) $(DASHBOARD_BIN)
	@echo "All demos built successfully."

clean:
	rm -f $(TARGETS) $(PERF_TARGETS) $(DASHBOARD_BIN) $(DASHBOARD_SDL3_BIN) $(DASHBOARD_PERF_BIN) $(TEST_BIN) $(SINGLE_PASS_BIN) $(HARD_ASSERT_BIN) $(CONFIG_OVERRIDE_BIN) $(OFFSET_STACK_OVERRIDE_BIN) $(UNDO_DISABLED_BIN) $(WRAP_PIECES_BIN) $(FRAME_CHECK_BIN) $(DEFAULTS_ONCE_BIN) $(CPP_PATH_BIN) $(TEST_SDL3_BIN) $(TEST_RAYLIB_BIN) $(PERF_TEST_BIN) $(TEST_ASAN_BIN) $(WRAP_PIECES_ASAN_BIN) $(PERF_EDITOR_BIN) $(WASM_SRC_DIR)/gallery.wasm $(WASM_SRC_DIR)/index.html
	rm -rf $(WASM_SITE_DIR) $(GALLERY_WASM_SITE_DIR) $(WEB_CHECK_DIR)

# Help target
help:
	@echo "Available targets:"
	@echo "  all          - Build all Raylib demos + the dashboard showcase into ./$(DEMO_DIR)/ (default)"
	@echo "  debug        - Build ./$(DEMO_DIR)/layout with debug flags"
	@echo "  release      - Build ./$(DEMO_DIR)/layout with release optimization"
	@echo "  clean        - Remove built demo executables from ./$(DEMO_DIR)/"
	@echo "  <demo-name>  - Build a specific demo into ./$(DEMO_DIR)/<demo-name>"
	@echo "  dashboard    - Build the Stitch dashboard showcase (Raylib) into ./$(DASHBOARD_DIR)/dashboard"
	@echo "  dashboard_sdl3 - Build the dashboard showcase (SDL3) into ./$(DASHBOARD_DIR)/dashboard_sdl3"
	@echo "  dashboard_perf - Build the Raylib dashboard with WLX_PERF enabled"
	@echo "  sdl3_demo    - Build the SDL3 backend demo into ./$(DEMO_DIR)/sdl3_demo"
	@echo "  gallery_sdl3 - Build the SDL3 widget gallery into ./$(DEMO_DIR)/gallery_sdl3"
	@echo "  gallery_perf - Build the Raylib gallery with WLX_PERF enabled"
	@echo "  gallery_sdl3_perf - Build the SDL3 gallery with WLX_PERF enabled"
	@echo "  wasm-site    - Package the bare-WASM dashboard showcase into ./$(DASHBOARD_SITE_DIR)/"
	@echo "  dashboard-wasm-site - Alias for wasm-site"
	@echo "  gallery-wasm-site - Package the bare-WASM gallery into ./$(GALLERY_WASM_SITE_DIR)/ (coexisting reference)"
	@echo "  pages-site   - Assemble the GitHub Pages tree in ./$(WASM_SITE_DIR)/: front page at the root, dashboard/ and gallery/"
	@echo "  wasm-bare    - Alias for wasm-site"
	@echo "  test         - Build and run the unit test suite"
	@echo "  perf-test    - Build and run tests with WLX_PERF enabled"
	@echo "  test-asan    - Run the test runner under ASan + UBSan with leak detection on"
	@echo "  test-sdl3    - Run the SDL3 adapter test headless (needs SDL3 and SDL3_ttf)"
	@echo "  test-raylib  - Run the Raylib adapter test against a stand-in (needs raylib.h, no window)"
	@echo "  check-sdl3-ndebug - Compile the SDL3 targets as a release build (NDEBUG, -O2, -Werror)"
	@echo "  docs-check   - Check the docs: examples, README pair, anchors, names, registries, option defaults, identity, front page facts"
	@echo "  web-check    - Check the web host's text measuring in headless Chrome and Firefox (needs a local browser)"
	@echo "  test-demos   - Build all Raylib demos and verify exit codes"
	@echo "  help         - Show this help message"
