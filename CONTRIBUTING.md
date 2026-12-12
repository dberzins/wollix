# Contributing

Wollix has not reached 1.0. Until the API is frozen for 1.0, a minor release
(0.x.0) can change an existing name, default or signature, or the backend
contract; every such change is listed under `Changed (Breaking)` in the
[CHANGELOG](CHANGELOG.md) with its migration. A patch release (0.x.y) does
not break anything. The freeze will come in a release announced as the 1.0
candidate. Internals can change in any release.

**Code contributions (pull requests) are not being accepted before v1.0.0.**
PRs opened now will likely be closed — the internals they touch may not
survive the next release.

What IS very welcome right now, as GitHub issues:

- Bug reports with a minimal reproducing snippet
- API feedback and friction reports from real usage
- Platform reports (CI covers Linux with gcc and clang, macOS with Apple
  clang, and Windows with MSVC through CMake; other compilers, older
  toolchains and real applications are what we cannot see)

## Building and tests

Two build descriptions exist and CI runs both: the `Makefile` is the
developer tool (demos, perf gates, the WASM sites, `make test`), and
`CMakeLists.txt` is the consumer surface (`find_package(wollix CONFIG)`,
`add_subdirectory`, `FetchContent`; `-DWOLLIX_BUILD_TESTS=ON` registers the
same test binaries with CTest, and it is what the Windows/MSVC leg runs).
A test binary added to the Makefile's `test` target is added to the CMake
test list in the same commit, and vice versa. Both also run the web host's
tests under `node --test` (`tests/web_host.test.mjs`), so `node` is a test
dependency. The one CTest test without a
Makefile twin is `cmake_consumer`: it installs the package and builds a
separate project against it (`tests/cmake_consumer/`), which only the CMake
build can do.

```bash
make test                                   # the Makefile suite
cmake -B build && cmake --build build && ctest --test-dir build   # the same suite through CTest
```

On a multi-config generator (Visual Studio, the Windows/MSVC leg) the build
and test steps each take the configuration: `cmake --build build --config Debug`
and `ctest --test-dir build -C Debug`.

[tests/README.md](tests/README.md) maps the tests tree: the runner and the
standalone programs, how to run one suite by name, the shared fixtures, and
where a new test goes.

## Adding a widget

A widget touches these places; the check that holds each one is named in
parentheses.

1. **The option struct**, `WLX_<Name>_Opt`, in `wollix.h`. It embeds the
   narrowest `WLX_*_FIELDS` groups it reads; a field the widget does not
   read is not declared on it. Every field's comment opens with its unset
   rule: `[Z]`, `[U]`, `[U signed]`, `[gap]`, `[0 unset]` or `[literal]`
   ([SENTINEL.md](docs/SENTINEL.md)). `bool from_defaults` is the last
   field. (`make docs-check`, rules)
2. **The defaults:** the `wlx_default_<name>_opt(...)` macro, which sets
   `.from_defaults = true`, installs each group's `WLX_*_DEFAULTS` and then
   the struct's own defaults; and `wlx_<name>_opt_defaults(void)`,
   declared with the others and defined as the macro. (`make docs-check`,
   registries)
3. **A row in `tests/option_structs.h`**, listing the groups the struct
   embeds. The defaults-once test, the `from_defaults` marker test, the
   group-defaults test and the C++ path test cover the struct through it.
4. **The entry:** `wlx_<name>_impl(ctx, ..., opt, file, line)` and the
   call-site macro `wlx_<name>(ctx, ..., ...)`, which passes `__FILE__`
   and `__LINE__`. The impl opens with `WLX_DBG_OPT_DEFAULTS`, resolves
   its options in a `wlx_resolve_opt_<name>`, and brackets its body with
   `wlx_widget_open` / `wlx_widget_close`. Chrome, glyph rows and other
   shared blocks come from the shared helpers, never a copy.
5. **Types:** a count, or an index that can never be "none", is a
   `size_t`; a value carrying a sentinel for "none", "next" or "the
   cursor" is an `int`. A constant that another widget reads has a
   neutral name (`WLX_TEXT_*`, not `WLX_<WIDGET>_*`).
6. **A field group's COPY:** a field added to a group with a
   `WLX_*_COPY(src)` is added to the copy too. (`make test`, option_copy)
7. **Theme knobs**, if the widget has any: `WLX_Theme` and every bundled
   preset.
8. **The docs:** an entry and an option table in `docs/API_REFERENCE.md`,
   its section in `docs/WIDGETS.md`, and an `Added` line in the
   CHANGELOG. (`make docs-check`: names, anchors and options, which
   compiles each table's defaults against the struct)
9. **Tests** for its behaviour, under `make test`, and in the CMake test
   list if it is a new test binary.

Full contribution guidelines (including AI-assisted-contribution disclosure)
will arrive with v1.0.0.
