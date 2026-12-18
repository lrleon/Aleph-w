# Contributing to Aleph-w

Thanks for your interest in improving Aleph-w! This document describes how to
set up your environment, the coding conventions we enforce, and the pull-request
workflow.

By participating you agree to abide by our
[Code of Conduct](CODE_OF_CONDUCT.md).

## Table of Contents

- [Getting Started](#getting-started)
- [Build & Test](#build--test)
- [Coding Conventions](#coding-conventions)
- [Documentation](#documentation)
- [Commit Messages](#commit-messages)
- [Pull-Request Workflow](#pull-request-workflow)
- [Developer Certificate of Origin (DCO)](#developer-certificate-of-origin-dco)
- [Reporting Bugs & Security Issues](#reporting-bugs--security-issues)

## Getting Started

Aleph-w is a C++20, header-dominant library. All code lives in
`namespace Aleph`. Required system libraries:

```bash
sudo apt-get install -y libgmp-dev libmpfr-dev libgsl-dev libx11-dev \
  libtclap-dev libgtest-dev
```

GoogleTest is auto-fetched if not installed. With `ALEPH_WITH_GSL` ON, its
default until 8.0.0, Aleph links GSL and the tests compare with it; without
`libgsl-dev`, configure with `-DALEPH_WITH_GSL=OFF`, and those comparisons
are skipped.

## Build & Test

We use CMake with Ninja:

```bash
# Configure and build
cmake -S . -B build -G Ninja
cmake --build build

# Build a single test target
cmake --build build --target geom_algorithms_test

# Run all tests
ctest --test-dir build --output-on-failure

# Run tests matching a pattern (CTest regex)
ctest --test-dir build -R dynlist --output-on-failure

# Run specific GTest cases within a binary
./build/Tests/geom_algorithms_test --gtest_filter="*ShortestPath*"
```

Tests live in `Tests/*.cc`; each `.cc` produces `build/Tests/<name>`.

> **Note:** The library is built under the rules of strict aliasing: no build
> sets `-fno-strict-aliasing`. Those rules let an object be accessed through
> an lvalue of its own type, of the signed or unsigned type that corresponds
> to it, or of `char`, `unsigned char` or `std::byte`. An access through an
> lvalue of any other type needs a type marked with `ALEPH_MAY_ALIAS` (see
> `ah-aliasing.H`) and a case in one of `Tests/strict_aliasing_*_test.cc`,
> which GCC and Clang build at `-O2` in every build type (MSVC and clang-cl
> build them with the options of the build type).

Before opening a PR, make sure:

- `cmake --build build` is clean (no new warnings).
- `ctest --test-dir build --output-on-failure` is green.
- New public APIs are documented (see [Documentation](#documentation)).

## Coding Conventions

These are enforced in review; please follow them to keep diffs small.

- **Header naming**: `tpl_<name>.H` (templates), `ah-<name>.H` (utilities),
  `<Algorithm>.H` (algorithms). Headers are flat in the repository root.
- **Style**: 2-space indentation, GNU/K&R braces, traditional include guards
  (no `#pragma once`).
- **Operators**: prefer `and`, `or`, `not` over `&&`, `||`, `!`.
- **Containers**: **always** prefer Aleph containers (`Array`, `DynList`,
  `DynSetTree`, …) over the STL. Documented exceptions live in
  [`docs/std-vector-whitelist.md`](docs/std-vector-whitelist.md).
- **Error handling**: use the Aleph macros from `ah-errors.H`
  (`ah_out_of_range_error_if`, …). Never use raw `throw`.
- **Strict aliasing**: read and write an object as the type that it has. An
  access that cannot do so goes through a type marked with `ALEPH_MAY_ALIAS`
  (see `ah-aliasing.H`) and has a case in one of
  `Tests/strict_aliasing_*_test.cc`. A CI gate (`Strict-aliasing gate`,
  `scripts/ci_strict_aliasing_warnings.rb`) passes the tests and the examples
  through GCC with `-Wstrict-aliasing=1` and fails on a cast that it warns of,
  unless it is one of those of `scripts/strict_aliasing_allowed.list`, a list
  that only shrinks.
- **Integer types**: a `long` has 32 bits on 64-bit Windows, where a container
  may hold 2^31 items or more. Use `std::ptrdiff_t` for a position or a
  difference, `size_t` for a count, and `long long` or a type of `<cstdint>`
  for a number of a given width. `policy-checks` fails if a file of the
  library names the type `long` more times than before
  (`scripts/ci_policy_checks.rb`). Where `long` is the type that an interface
  from outside the library takes or gives, end the line with
  `// long-interop: <why>`.

## Documentation

Public APIs require Doxygen comments in **English**: `@brief`, `@param`,
`@return`, `@throws`, `@note`. Headers in the cellular-automata module also
carry `@par Complexity` and `@par Thread-safety`. A CI gate
(`Header docstring coverage gate`) checks that changed public declarations are
documented.

Each `cpp` block of `README.md` and `README.es.md` has to compile as it is
written: a whole program, or a fragment with its `#include` lines and
everything that it uses. Code that is not meant to compile goes in a `text`
block. A CI gate (`Guides gate`, `scripts/ci_guide_examples.rb`) compiles the
blocks and checks that the headers in the tables of the two guides have the
names that the tables give to them; another job links the blocks with the
library and runs them.

## Commit Messages

This repository uses [Conventional Commits](https://www.conventionalcommits.org/).
The PR **title** is linted (`conventional-pr` workflow) because we squash-merge,
so the PR title becomes the commit on `master`. Examples:

```
feat(ca): add per-axis boundary mix
fix(core): correct off-by-one in DynList::remove
docs(readme): document find_package usage
refactor(core): use get_it() for container iterators
```

Allowed types: `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`,
`build`, `ci`, `chore`, `revert`. Breaking changes use `!` (e.g. `feat(ca)!:`)
and must be described in [`CHANGELOG.md`](CHANGELOG.md).

## Pull-Request Workflow

1. Fork and create a topic branch off `master`
   (`git checkout -b feat/my-change`).
2. Make focused commits. Keep one logical change per PR; large phases should be
   split into several PRs.
3. Add or update tests for any behavioral change.
4. Update `CHANGELOG.md` under the appropriate section
   (Added/Changed/Deprecated/Removed/Fixed/Security).
5. Ensure CI is green (build, tests, sanitizers, coverage, conventional-pr).
6. Open the PR with a Conventional-Commit-style title and a clear description.

We do not revert third-party or unrelated changes without explicit agreement.

## Developer Certificate of Origin (DCO)

We require the [Developer Certificate of Origin](https://developercertificate.org/).
Sign off every commit to certify you wrote the code or have the right to submit
it under the project's MIT license:

```bash
git commit -s -m "feat(ca): add per-axis boundary mix"
```

This appends a `Signed-off-by: Your Name <you@example.com>` trailer. Commits
without a sign-off may be asked to amend before merge.

## Reporting Bugs & Security Issues

- **Bugs / feature requests**: open a GitHub issue with a minimal reproducer.
- **Security vulnerabilities**: **do not** open a public issue — follow
  [`SECURITY.md`](SECURITY.md) for private disclosure.