# Tests

Three kinds of test program live here.

- **The runner** (`test_runner`). `test_main.c` includes every other
  `tests/*.c` file into one translation unit and runs their suites;
  `test_second_tu.c` is its second translation unit, which sees only the
  public half of `wollix.h`. Most tests belong here.
- **Standalone programs** (`standalone/`). Each builds as its own
  translation unit because it needs flags or overrides the runner cannot
  share: a lowered limit, `NDEBUG`, `WLX_FRAME_CHECK`, a C++ compiler, a
  backend adapter, `-O2` timing. `test_wrap_pieces.c` is the wrapped editor
  with pieces of 200 bytes, so that a short document has many piece ends.
- **The web host tests** (`web_host.test.mjs`). The JavaScript host's
  frame scheduler, command key, list of kept shortcuts, input writer and
  advances algorithm under `node --test`, without a browser.

`cmake_consumer/` is the install check CTest runs: a project that finds
Wollix through `find_package`.

## Running

```bash
make test                          # the runner, the standalone programs, the web host tests
./tests/test_runner grid text_probe  # only the named suites; an unknown name fails the run
make perf-test                     # the runner with WLX_PERF: the allocator-counting tests
make test-asan                     # the runner and test_wrap_pieces under ASan and UBSan, leak detection on
make test-sdl3                     # the SDL3 adapter, headless
make test-raylib                   # the Raylib adapter, against a stand-in for its input calls
make perf-editor                   # editor frame cost against document size; run it alone
```

A suite's name is the one in its `SUITE(...)` line, and the runner prints
it above the suite's results.

## Shared headers

- `tests.h`: `TEST`, `SUITE`, `RUN_TEST`, `RUN_SUITE`, the assertions and
  the suite filter.
- `test_mock_backend.h`: a backend with no-op draws, the frame helpers
  (`test_ctx_init`, `test_frame_begin`, `test_frame_end`) and a recording
  stream for comparing two widgets' draw calls.
- `fixtures/recorder.h`: the mock backend with every draw call recorded
  (`rec_backend`, `rec_reset`, `rec_count`, `rec_nth`, `rec_last`,
  `rec_find`), its frame helpers and marker colors, for tests that check
  what a frame drew.
- `fixtures/editor.h`: the editor fixtures several files share: `ev_`
  (frames, the editor's state and index, captures), `gc_` (frames that
  count measure calls), `wo_` (the window's origin), `ew_` (frames with
  wrap) and `tue_` (index parity).
- `fixtures/text.h`: grapheme clusters by byte length (`GR_*`) and the
  line-separator corpora.
- `fixtures/example_take_focus.h`: an example of the documentation, word for
  word, so that a test can run it; `make docs-check` compares the two.
- `fixtures/focus_scene.h`: pages of numbered widgets and one question, who has
  the focus ring and does it show whole (`fs_`), for tests that drive an
  interface by keyboard.
- `fixtures/wasm_host.h`: a host stand-in for the WASM adapter, off
  wasm, that counts its measuring calls.
- `option_structs.h`: every option struct, listed once; the defaults and
  sentinel tests and `make docs-check` read it.

## Adding a test

- **A test in an existing file:** write the `TEST`, then add its
  `RUN_TEST` to the file's `SUITE`.
- **A new runner file:** include it from `test_main.c` and add its
  `RUN_SUITE` to `main`. A helper a second file needs moves under
  `fixtures/`, rather than being reached through include order.
- **A standalone program:** put it under `standalone/`, give it a rule
  in the Makefile's `test` list and a `wollix_add_test` line in
  `CMakeLists.txt`. The two lists mirror each other.

A test should fail when its subject breaks. Before trusting a new one,
break the code it covers and see it fail.
