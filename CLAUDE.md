# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

vlibc (`cerastes-verifier/vlibc`) is a C standard library for C and C++ whose functions carry cerastes contracts. It
holds contract headers and verified implementations. Users can include its headers and link its library in their
ordinary builds, and cerastes reads the same contracts when it verifies a program. Its math counterpart is vlibm
(`cerastes-verifier/vlibm`, checked out at `../vlibm`). Both are verified with cerastes, a deductive verifier for C and
C++, checked out at `../cerastes`. cerastes will pin vlibc as the git submodule `third_party/vlibc`.

Status: vlibc's half of cerastes milestone M4.5d1 is done (the layout, CMake, tests, CI, and `<vlibc/stdlib.h>` with
trusted contracts for `abort`, `exit` and `_Exit`), and so is its half of M4.5d2a (cerastes decision 0047, the heap):
trusted contracts for `malloc`, `calloc` and `free`. `realloc` gets its contract in cerastes's M4.5e2. There are no
implementations yet (`src/` arrives with M4.5d2v, the allocator, and M4.6). cerastes's half of each milestone is
separate: the driver's include order, the trust rule, the `third_party/vlibc` pin and the encoder. Check
`../cerastes/plan.md` before assuming cerastes reads vlibc's contracts.

The owner's directive (2026-11-03, cerastes questions 121 and 122): vlibc holds complete implementations of the
functions it covers, usable without cerastes and verified as cerastes becomes able to. This amends decision 0030
item 2, which made the malloc family trusted-only. The allocator is cerastes's M4.5d2v, right after M4.5d2a. It
replaces the platform's allocator under the standard names:
- a portable C23 core over regions;
- pages from `mmap`;
- glibc's documented replacement set (`malloc`, `free`, `calloc`, `realloc`, `aligned_alloc`, `memalign`, ...);
- on macOS, a malloc zone made the default zone, so libSystem's own allocations use vlibc too;
- thread-safe.

Its contracts stay trusted until cerastes verifies the core (which needs arrays, pointer arithmetic, predicates and
char storage, so after M4.6). The page and zone glue stay trusted for good. The reason for replacing rather than
adding: C23 7.1.3 makes a library outside the implementation that defines `malloc` undefined behaviour, glibc
documents how to replace its allocator, and on macOS a static `malloc` rebinds only the program's own calls, so
freeing what libSystem allocated would corrupt the heap.

## Commands

- `scripts/check.sh` configures, builds and tests with both of this platform's CI compilers, in `build/gcc` and
  `build/clang`. `scripts/check.sh clang` (or `gcc`) runs one. The compilers are fixed per platform in the script:
  - Linux: `gcc-16`, and `clang-21` with `-stdlib=libc++` (cerastes's Linux front end reads libc++ 21).
  - macOS: Homebrew's `gcc-16`, and the Command Line Tools' `clang`.
- `<cerastes.h>` comes from `../cerastes/include`. To use another directory, set `VLIBC_CERASTES_INCLUDE_DIR`: as an
  environment variable for `check.sh`, or as a cache variable for CMake.
- To run one test after a first `check.sh`: `cmake --build build/clang && ctest --test-dir build/clang -R 'stdlib\.exit'`.
  Run tests are named `<header>.<function>.<explicit|shim>.<c|cpp>`.
- Header checks are build targets, not ctest tests: a header that fails in any form breaks `cmake --build`. The
  generated translation units are in `build/<compiler>/test/headers/`.
- CI (`.github/workflows/ci.yml`) runs `scripts/check.sh <compiler>` for each compiler on `ubuntu-26.04` (x86-64) and
  `xcode-27` (arm64), the runners cerastes uses. It checks out cerastes's `include/` next to vlibc, at the commit in
  `CERASTES_COMMIT`. Move that commit deliberately, to a commit on cerastes's `main`.

## Layout

- `include/vlibc/<name>.h` is both the explicit header and the shim:
  - Users reach it as `<vlibc/<name>.h>` with `include/` on the path (CMake target `vlibc::vlibc`).
  - A bare `<name.h>` reaches it when `include/vlibc` comes first: the cerastes driver's `--sys_include`, or a user's
    `-I` (CMake target `vlibc::shim`). So that directory holds only headers named after C standard headers.
- Each header follows the same shape (see `stdlib.h`):
  - It has the include guard `VLIBC_<NAME>_H`. The tests check it.
  - Inside the guard it does `#include_next <name.h>`, then `#include <cerastes.h>`, then redeclares the functions
    with their contracts. A header that the platform includes several times in partial modes (`__need_*`, as for
    `<stddef.h>`) would need the `#include_next` outside the guard, as libc++ does.
  - Redeclarations use the C standard's signature with no attributes, no `extern "C"` and no `noexcept`. GCC 16 and
    Clang 21 accept that after glibc 2.43, the macOS SDK, libc++ and libstdc++. Not even `[[noreturn]]`: in C++
    Clang rejects it when the platform's first declaration has only GNU `__attribute__((__noreturn__))`. "Never
    returns" is written `CERASTES_ENSURES(false)`. The one exception to "no attributes" is cerastes's marker macros
    (`CERASTES_REF_TO_UNINIT` on `malloc` and on `free`'s parameter), which expand to nothing for ordinary compilers.
  - Every identifier in a contract (the arguments of `CERASTES_REQUIRES` and `CERASTES_ENSURES`) is reserved or `NULL`,
    `false` or `true`: parameters are named `__name`, the result binder is `__r`, and the specification functions are
    `cerastes_*` (`cerastes_owns_block`, `cerastes_zeroed`). A program's macro over an ordinary name could otherwise
    change a trusted contract. cerastes's `scripts/vlibc_contracts.py` enforces the rule (decision 0047 item 1).
  - Each trusted declaration is tagged `// cerastes:trusted-contract vlibc: <name> <reason> (C23 <section>)`.
- `test/CMakeLists.txt` finds every header in `include/vlibc` by itself. It compiles each one in five forms: alone,
  after the platform header, before it, through the shim, and (C++, libc++) through `<c<name>>`. Run tests for a new
  header's functions are written by hand (`test/stdlib_run.c`, `test/expect_end.cmake`).

## Requirements for every function

- **Languages:** each function compiles and behaves the same as C23 and as C++20. Headers are written in the common
  subset of the two and declare each function with the C standard's signature.
- **CI:** each function builds and runs in CI on Linux x86-64 and on macOS arm64, with GCC and with Clang on both.
  Don't rely on declarations specific to the Apple SDK or to glibc unless the other platform has its own path. On
  macOS, `gcc` and `g++` are Apple Clang, so GCC has to be invoked by its versioned name (`gcc-16`).
  Decision 0030 item 5 adds that CI compiles every header with Clang and GCC, as C23 and as C++20, with
  `-Wall -Wextra -Werror`; CMake applies those flags to everything vlibc compiles. Once there are implementations, CI
  also verifies them with the cerastes commit it names. cerastes's runners and toolchain pins, which vlibc follows,
  are in `../cerastes/internal/decisions/0016-ci.md` and `0031-linux-ci.md`.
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
  `free` (declared, from cerastes M4.5d2a), `realloc` (from M4.5e2), `abort`, `exit` and `_Exit`. Functions that can be
  written in C (`strlen`, `memcpy`, `memcmp`, `strcmp` and their neighbours) get verified implementations in `src/`.
  Those are built as `libvlibc`, which users may link. A user who doesn't link it gets the platform's implementation
  under the same contract. The malloc family also gets implementations (the allocator, M4.5d2v, above), trusted until
  cerastes can verify them.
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
- M4.5d2a: the contracts of `malloc`, `calloc` and `free` (the heap in the encoder); M4.5d2v: the allocator that
  replaces the platform's; M4.5d2b: owning locals, globals and fields.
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
