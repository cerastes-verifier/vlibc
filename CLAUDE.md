# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

vlibc (`cerastes-verifier/vlibc`) is a C standard library for C and C++ whose functions carry cerastes contracts. It
holds contract headers and verified implementations. Users can include its headers and link its library in their
ordinary builds, and cerastes reads the same contracts when it verifies a program. Its math counterpart is vlibm
(`cerastes-verifier/vlibm`, checked out at `../vlibm`). Both are verified with cerastes, a deductive verifier for C and
C++, checked out at `../cerastes`. cerastes will pin vlibc as the git submodule `third_party/vlibc`.

Status: only the license files exist so far. There is no build system, test suite or CI yet. Add their commands here
when they land.

## Requirements for every function

- **Languages:** each function compiles and behaves the same as C23 and as C++20. Headers are written in the common
  subset of the two and declare each function with the C standard's signature.
- **CI:** each function builds and runs in CI on Linux x86-64 and on macOS arm64, with GCC and with Clang on both.
  Don't rely on declarations specific to the Apple SDK or to glibc unless the other platform has its own path. On
  macOS, `gcc` and `g++` are Apple Clang, so GCC has to be invoked by its versioned name (for example `gcc-15`).
  Decision 0030 item 5 adds that CI compiles every header with Clang and GCC, as C23 and as C++20, with
  `-Wall -Wextra -Werror`. Once there are implementations, CI also verifies them with the cerastes commit it names.
  cerastes's own CI runners and toolchain pins are in `../cerastes/internal/decisions/0016-ci.md` and
  `0031-linux-ci.md`.
- **License:** every file is dual-licensed under BSL-1.0 (`LICENSE-BSL`) and Apache-2.0 WITH LLVM-exception
  (`LICENSE-APACHE`), and its header comment carries
  `SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception`. This dual license replaces the Apache-only
  license in decision 0030 item 1.
- **Contracts:** each function has a cerastes contract that states what it computes, not only that it is safe to call.

## Design

vlibc's design is cerastes decision 0030 (`../cerastes/internal/decisions/0030-vlibc.md`). Read it before adding a
header. Check with the owner before vlibc departs from it. In short:

- **Trusted contracts vs verified implementations.** Functions that can't be written in C, or that cerastes can't
  verify, get a bodyless declaration with a trusted contract and a reason tag. This covers `malloc`, `calloc`,
  `realloc`, `free`, `abort`, `exit` and `_Exit`. Functions that can be written in C (`strlen`, `memcpy`, `memcmp`,
  `strcmp` and their neighbours) get verified implementations in `src/`. Those are built as `libvlibc`, which users
  may link. A user who doesn't link it gets the platform's implementation under the same contract.
- **Two ways in.**
  - Users can write `#include <vlibc/stdlib.h>` explicitly. With an ordinary compiler it forwards to the platform's
    declarations.
  - In verify mode the cerastes driver puts a shim directory first on the system include path (`--sys_include`), so
    a bare `#include <stdlib.h>` reaches vlibc.
  - Each shim has its own include guard and does `#include_next <stdlib.h>`. It then redeclares the functions with
    their contracts *after* the system declaration. That order needs no `extern "C"` in C++.
  - The shim `#undef`s the macros that select `_FORTIFY_SOURCE` forms such as `__builtin___memcpy_chk`.
- **Trust.** cerastes treats vlibc's directories as a library class, decided by path. They are not system
  directories, so inline helpers, predicates and pure functions in vlibc headers are verified like user code.
  - The names vlibc covers are reserved. Their contract must come from vlibc.
  - "Does not return" must come from vlibc's declaration (`ensures(false)` or `[[noreturn]]`), never from the SDK's
    attributes.
  - Every trusted contract has a must-fail test in cerastes, and each move of the submodule pin is audited. Changing
    a trusted contract here is a soundness change on the cerastes side.
- **What vlibc never holds:** contracts for functions that cerastes rejects for other reasons. These are variadic
  functions such as `printf` (decision 0012), floating point and locales. They stay out until the cerastes milestone
  that lifts the rejection.

The milestones that fill vlibc are in `../cerastes/plan.md`:

- M4.5d1: the layout, the license, CI, the pin, both include paths, and `abort`/`exit`/`_Exit` moved out of the
  encoder's table.
- M4.5d2: the `malloc` family.
- M4.6: `<string.h>`.

## Cerastes annotations

- Contracts use the `CERASTES_*` macros from `<cerastes.h>` (source: `../cerastes/include/cerastes.h`). That header
  must be on the include path; don't copy it into this repo.
- With an ordinary compiler the macros expand to nothing, so annotated code is plain C or C++. The exceptions are
  `CERASTES_PURE` and `CERASTES_PREDICATE`, which expand to `inline`. Under the cerastes front end each macro becomes a
  `[[cerastes::…]]` attribute.
- The attribute namespace is closed. It holds `requires`, `ensures`, `invariant`, `decreases`, `check`, `fold`,
  `unfold`, `predicate` and `pure`. Never write `assert` (use `check`). There is no `assume`.
- Write `CERASTES_PURE` and `CERASTES_PREDICATE` first in a declaration, before `static`, `constexpr` and the return
  type.
- Permissions, ownership and C spec functions are in decisions 0028 (memory model) and 0029 (ownership annotations).
  Placement rules are in `../cerastes/internal/decisions/0006-annotation-language-v0.md`. The user docs are in
  `../cerastes/doc/modules/ROOT/pages/annotations.adoc`.
- Don't invent attributes or spec functions. If a contract needs one, raise it as a design question for cerastes.

## Git

- Commit to local `main` without asking, at the end of a session and after each change the owner asks for. Never
  push; the owner pushes.
- Never add a `Co-Authored-By: Claude` trailer, or any other Claude attribution, to a commit.
