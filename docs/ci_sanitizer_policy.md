# CI sanitizer and platform skip policy

This document is the single source of truth for *which* tests CI excludes
on *which* sanitizer / platform combinations, plus the rationale for each
exclusion. It is referenced from `.github/workflows/ci.yml` and
`.github/workflows/ci-platform.yml`.

The current shape was driven by Phase 16 of the CA industrial roadmap
(an internal planning document kept outside the repository).

## Sanitizer matrix

| Job   | Compiler | Sanitizer            | Source flag                           | Notes |
|-------|----------|----------------------|---------------------------------------|-------|
| `sanitizers` | gcc   | ASan + UBSan combined | `-DALEPH_USE_SANITIZERS=ON`           | Existing combined run. ASan dominates so UBSan signals can be noisy. |
| `memory-sanitizer` | clang | MemorySanitizer | `-DALEPH_USE_MEMORY_SANITIZER=ON` | Targeted `Regular_Polygon` default-state probe; intentionally independent of prebuilt GoogleTest. |
| `tsan`       | clang | ThreadSanitizer       | `-fsanitize=thread`                   | Targets the CA `Parallel_Engine`, `thread_pool` and graph automaton concurrency. |
| `ubsan`      | clang | UBSan only            | `-fsanitize=undefined -fno-sanitize-recover=undefined` | Split out from the combined job so the signal is not masked by ASan. |

### Why split UBSan from the combined ASan+UBSan?

Two reasons:

1. **Cleaner signal.** When both sanitizers are active and ASan fires
   first, UBSan reports often arrive after the process has already been
   terminated, making them hard to interpret.
2. **Different fail-fast policy.** UBSan with `halt_on_error=1` plus
   `-fno-sanitize-recover=undefined` aborts the run on the first
   diagnostic. That is desirable for UBSan (signed overflow / vptr
   violations are bugs that mask others), but unwanted with ASan, where
   memory-leak reports legitimately come at process exit.

## Skipped tests by sanitizer

No sanitizer job excludes a test by name. `memory-sanitizer` builds and
runs a single test (see its section below); the others run every test that
their compiler builds (see
[Tests that only some compilers build](#tests-that-only-some-compilers-build)).
A test case that cannot run under a sanitizer skips itself, or is compiled
as a disabled test, as the cases below do (see
[Source-level skips](#source-level-skips)).

A `ctest -E` regex, where one is needed, must match the names that CTest
gets from `gtest_discover_tests`, which are GoogleTest names
(`Suite.Test`; `ctest -N` lists them), not the name of the test program.
Until 7.0.1 the workflows excluded `hash_statistical_test`,
`tpl_ca_parallel_engine_test.*Stress`, `ca_animation_sinks_test`,
`file_b_tree_test`, `file_bplus_tree_test` and `timeoutQueue_test`, and
none of those patterns matched a test, so those tests already ran
everywhere they are built.

### `tsan` (ThreadSanitizer)

`HashStatisticalTest`, the statistical sweep of `hash_statistical_test`,
takes about a minute under TSan.

`prefix_tree_test` skips 4 individual cases (`InsertWordCleansDetachedPathOnAllocationFailure`,
`CloneCleansPartialCopyOnAllocationFailure`, `OwnsRootAndDestroysNodes`,
`CopyAssignmentKeepsOldTreeOnAllocationFailure`) via `GTEST_SKIP()` inside
the test source itself, not a `ctest -E` regex: those tests rely on
`prefix_tree_test.cc`'s own global `operator new`/`delete` overrides to
inject allocation failures, which collide at link time ("multiple
definition") with TSan's own strong `operator new`/`delete` replacements
(`tsan_new_delete.cpp.o`). The overrides are compiled out under TSan
(detected via `__SANITIZE_THREAD__` / `__has_feature(thread_sanitizer)`),
so the whole binary still links; the 4 cases that depend on them report
`SKIPPED` at run time instead.

`tree_allocation_test` follows the same pattern: it counts allocations, and
makes them fail, by replacing the global allocation functions, so under
TSan (and under ASan, MSan and HWASan, which also bring their own
allocator) the replacement is compiled out and the 6 cases that use it
(`constructing_a_tree_does_not_allocate`, `moving_a_tree_does_not_allocate`,
`insert_and_remove_allocate_only_the_node`, `iterating_does_not_allocate`,
`advancing_on_a_deep_tree_allocates`,
`adaptors_propagate_the_bad_alloc_of_a_deep_tree`) report `SKIPPED`.
`noexcept_specifications_hold` still runs.

`hash_allocation_failure_test` follows the pattern of `prefix_tree_test`:
it makes allocations fail by replacing the global allocation functions, so
under TSan the replacement is compiled out and its 6 cases report
`SKIPPED`. Under ASan it runs: it also replaces the `std::nothrow_t` forms,
which GoogleTest calls, so that ASan's `operator new` never hands memory
to the test's `operator delete`.

`thread_pool_start_failure_test` makes the start of a worker thread fail
in the same way, so under TSan its 2 cases report `SKIPPED`. They also
skip themselves where starting a `std::thread` does not allocate through
the global `operator new`. Like `hash_allocation_failure_test`, it
replaces the `std::nothrow_t` forms and runs under ASan.

`rope_test` also makes allocations fail by replacing the global
allocation functions: under TSan the 2 cases that need it
(`IdentityEditsDoNotAllocate` and
`FailedAllocationDuringConcatLeavesExistingRopesUnchanged`) report
`SKIPPED`.

`howard_fallback_memory_test` replaces them to record the largest
requests, so, as in `tree_allocation_test`, under TSan, ASan, MSan and
HWASan the replacement is compiled out and its 3 cases report `SKIPPED`.

`random_structures_test` looks at the heap of `malloc()`, through the
`mallinfo2()` of glibc, to see that a randomized structure takes the
memory of a Mersenne Twister only when it is asked for one. Under TSan,
ASan and MSan, which replace `malloc()`, the case that does it
(`ItHoldsNoMersenneTwisterUntilItIsAskedForOne`, of each structure)
reports `SKIPPED`.

Three cases fork the process.
`FileBTree.ReadOnlySharedLocksWorkAcrossProcesses` and
`FileBPlusTree.ReadOnlySharedLocksWorkAcrossProcesses` check the file
locks from child processes, and under TSan they report `SKIPPED`. The
death test `TimeoutQueueDeathTest.DeleteEventInQueueDirectlyThrows` is
compiled under TSan as a disabled test (`DISABLED_` prefix), which CTest
reports as `Not Run (Disabled)`: `ASSERT_DEATH` forks, and TSan does not
support `fork()` once the program has started threads.

### `ubsan` (UndefinedBehaviorSanitizer)

Runs every test it builds (Clang does not build `k2tree_test`).

### `sanitizers` (combined ASan + UBSan, gcc)

Runs every test. The cases that need the replaced allocation functions,
6 of `tree_allocation_test` and the 3 of `howard_fallback_memory_test`,
and the one of `random_structures_test` that looks at the heap of
`malloc()`, report `SKIPPED` here too (see the `tsan` section).

### `memory-sanitizer` (MemorySanitizer, clang)

This configuration statically checks `polygon.H`, then builds and runs only
`MemorySanitizer.RegularPolygonDefaultState`. The narrow dynamic scope is
deliberate: the system GoogleTest package and several external libraries are
not compiled with MemorySanitizer and otherwise report false positives before
Aleph tests start. The standalone probe reads every publicly observable scalar
in the default `Regular_Polygon` state without linking GoogleTest. Cppcheck
covers the private `angle_` and `beta_` members that the empty object's public
contract cannot read. Its `nullPointer` diagnostic for the two dereferences in
`Polygon::remove_vertex` (the preceding Aleph error macro already throws when
the pointer is null) is suppressed inline at each site via
`// cppcheck-suppress nullPointer`, so the check still covers the rest of
`polygon.H`.

## Skipped tests by platform

Of the cross-platform jobs in `ci-platform.yml`, only the Windows one
leaves tests out because of the platform: those that depend on POSIX-only
facilities or on programs that the runner does not provide. The macOS and
ARM64 jobs run every test they build, and with Clang they do not build all
of them (see
[Tests that only some compilers build](#tests-that-only-some-compilers-build)).

### `build-macos` (`macos-15`, `macos-15-intel`)

Runs every test it builds; AppleClang does not build `k2tree_test`. X11
is unavailable on the GitHub-hosted runners (no XQuartz) and ffmpeg is not
installed, but `ca_animation_sinks_test` needs neither: it checks that the
ffmpeg sink and the X11 viewer do nothing when they are disabled.

In `random_structures_test`, the case that looks at the heap of `malloc()`
(`ItHoldsNoMersenneTwisterUntilItIsAskedForOne`, of each structure) needs
the `mallinfo2()` of glibc, and reports `SKIPPED` here.

### `build-arm64-linux` (`ubuntu-24.04-arm`)

Same dependency surface as the gating Linux matrix; runs every test it
builds, which with Clang and libc++ leaves out `k2tree_test` and
`gmpfrxx_test`.

### `build-windows` (`windows-2022` × `msvc`, `clang-cl`)

The Aleph-w Windows port is restricted to the headless subset. The
`msvc` job builds with GSL (`ALEPH_WITH_GSL=ON`), and the `clang-cl` job
without it (see [Builds without GSL](#builds-without-gsl)).

Two skip levels exist on Windows:

1. **Compile-level** (`ALEPH_POSIX_ONLY_TESTS` in `Tests/CMakeLists.txt`):
   tests whose sources or transitive Aleph headers require POSIX-only
   facilities and do not compile under MSVC/clang-cl. They are removed
   from the build entirely. The POSIX-only library translation units
   (`ahDaemonize.C`, `socket_wrappers.C`, `useMutex.C`, `timeoutQueue.C`)
   are likewise excluded from `libAleph` in the root `CMakeLists.txt`.

| Test (compile-level skip)                       | Reason |
|-------------------------------------------------|--------|
| `ah_date_test`                                  | `ah-date.H` wraps POSIX `strptime`. |
| `ah_signal_test`                                | POSIX signals. |
| `ca_checkpoint_safety_test`                     | `fork()`-based crash-safety harness. |
| `concurrency_utils_test`                        | pthread wrappers (`useMutex.H`/`useCondVar.H`). |
| `file_b_tree_test`, `file_bplus_tree_test`      | Use `<sys/mman.h>` for memory-mapped storage tests; no Windows replacement currently. |
| `net_utils_test`                                | BSD sockets (`socket_wrappers.H`). |
| `ringfilecache`                                 | `ringfilecache.H` uses `<sys/time.h>`. |
| `timeoutQueue_test`                             | Uses `<sys/select.h>` for timing assertions. |
| `skiplist_test`                                 | `tpl_skipList.H` derives from a class with a zero-sized trailing array (`forward[0]`), which MSVC rejects (C2503). |
| `ntt_test`                                      | `ntt.H` requires `__uint128_t`. |
| `montgomery_test`                               | clang-cl defines `__SIZEOF_INT128__` but lacks the `__umodti3` runtime. |
| `gmpfrxx_test` and the geometry tests (`point_test`, `line_test`, `segment_test`, `polygon_test`, `quadtree_test`, `eepicgeom_test`, `euclidian_graph_test`, `robust_predicates_test`, `tikzgeom_test`, `tikzgeom_algorithms_test`, `geom_algorithms_test*`) | Need `gmpfrxx.C` (not built on Windows) or the compiled C++ operators of `libgmpxx` (`operator<<` on `mpq`/`mpz`), whose MinGW mangling `link.exe`/`lld-link` cannot resolve. |

A test that only needs to *print* a GMP value on failure (through
GoogleTest) can stay on Windows by asserting a `bool` instead, as
`point_utils_header_test` does.

2. **Run-level** (`ctest -E` filter in `ci-platform.yml`): tests that
   compile but cannot run on the CI runner.

| Test (CTest regex)                              | Reason for skip |
|-------------------------------------------------|-----------------|
| `PlanarityTest\.External`, `PlanarityTest\.ExternalGephi` | Run `ruby` and `python3` through `std::system` with POSIX shell redirections (`> /dev/null 2>&1`). |
| `CompilerSdk\.InstallHeadersSmoke`              | Compiles a program against the installed headers with GCC-style options (`-std=c++20`, `-I`). |
| `ThreadPoolTest\.BenchmarkVsStdAsync`           | Benchmark against `std::async`; left out with the Windows port (#58), with no recorded reason. |

3. **Inside a test**: parts that a test leaves out, or compares within
   a tolerance, on Windows.

| Test | On Windows |
|------|------------|
| `random_structures_test` | With MSVC, leaves out the `SkipList`, for the reason of `skiplist_test`. With MSVC and clang-cl, does not save and restore a generator with `gsl_rng_fwrite()` and `gsl_rng_fread()`: the `FILE` of their programs is one of the UCRT, which the GSL of MSYS2, of another C runtime, cannot write. The case that looks at the heap of `malloc()` (`ItHoldsNoMersenneTwisterUntilItIsAskedForOne`, of each structure) needs the `mallinfo2()` of glibc, and reports `SKIPPED`. |
| `ah_random_test` | With MSVC and clang-cl, compares the draws of `gaussian()` and `exponential()` with those of GSL within `1e-9 * max(1, abs(x))`, where `x` is the draw of GSL, instead of bit by bit: they take the logarithm of the UCRT, and the GSL of MSYS2 that of its own C runtime, which may differ from it in the last bits. |

These comparisons with GSL run in the `msvc` job: the `clang-cl` job,
without GSL, skips them.

The Windows job sets `-DALEPH_BUILD_X11_VIEWER=OFF` so the library does
not pull `libX11`. `ca-x11-viewer.H` is then compiled as a no-op stub
guarded by `__has_include(<X11/Xlib.h>)`.

### Tests that only some compilers build

Outside macOS the system `libgmpxx` is built with libstdc++, so its
compiled C++ operators do not link with libc++. `Tests/CMakeLists.txt`
therefore leaves out:

| Test | Condition |
|------|-----------|
| `k2tree_test`  | Built only with GCC: no Clang, AppleClang or Windows job builds it. |
| `gmpfrxx_test` | Skipped when Clang uses libc++ (`ALEPH_USE_LIBCXX`, or `-stdlib=libc++` in `CMAKE_CXX_FLAGS` or in the flags of the active build type) on a non-Apple host: the Clang jobs of `build-and-test` in `ci.yml` and of `build-arm64-linux`. Homebrew's GMP on macOS is built with libc++, so the test runs there. |

## Builds without GSL

The `without-gsl` job of `ci.yml` (Linux, GCC, Release, where GSL is not
installed), which builds the tests and the examples, and the `clang-cl`
job of `build-windows`, which builds the tests, configure Aleph-w with
`ALEPH_WITH_GSL=OFF`, its default from 8.0.0: a header or a library of
GSL that they still needed would fail them. There, the cases that
compare with GSL report `SKIPPED`, and the fixed hashes of the draws of
GSL, which the other cases check, stand for it.

| Test | Cases skipped without GSL |
|------|---------------------------|
| `ah_random_test` | `EveryDrawIsTheOneOfGsl`; `TheDrawsOfGslByTheirHashes` checks the hashes of its draws. |
| `random_structures_test` | `TheTreapPrioritiesAreTheNumbersOfGsl`, and the four `TheDeprecatedGslRng*` and, of each structure, `TheDeprecatedGslRngMakesTheMersenneTwisterOfOneWithoutASeed`, which need the deprecated `gsl_rng_object()`. |
| `random_source_test` | `ItsGslRngActsOnItsMersenneTwister`, which needs the `gsl_rng` of a source. |
| `random_generators_test` | `TheSeedsOfABloomFilterAreTheNumbersOfGsl`, `TheTableOfJswHashHasTheNumbersOfGsl` and `TheSampleOfAReservoirIsThatOfGsl`. |
| `lfit_test` | `TheFitIsThatOfGsl`. |

## Re-enabling a skipped test

1. Update the matching CTest regex in the workflow file.
2. Remove the corresponding row from this document.
3. Add an entry to the PR description explaining what changed (in the
   test or in the dependency surface) that unblocks the skip.

## Source-level skips

When a test case cannot run in some configuration because of the code
itself (for example, it replaces the global `operator new`, which the
sanitizer also replaces), prefer a `GTEST_SKIP()` in the test, guarded by
the macro that detects the configuration and with the reason in its
message, over a workflow-level filter, as `prefix_tree_test.cc` and
`tree_allocation_test.cc` do. The case then reports `SKIPPED` instead of
disappearing from the run.
