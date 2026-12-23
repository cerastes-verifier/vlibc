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
trusted contracts for `malloc`, `calloc` and `free`, and so is its half of M4.5d2v (cerastes decision 0050): the
allocator in `src/`, built as `libvlibc`, with run, stress and threaded tests under ASan/UBSan and TSan. `realloc` gets
its contract in cerastes's M8 (decision 0065 items 23 and 24). vlibc's half of M4.6 (`<string.h>`) is on the branch
`m4.6-v` (from `m4.6-string`), not yet on `main`: `<vlibc/string.h>` with cerastes's record 0075 item 14 contracts on
`memcpy`, `memset`, `memcmp`, `strlen`, `strcmp` and `strcpy` and on their `vlibc_` twins, the six implementations in
`src/string.c` (with its loop annotations: a `CERASTES_INVARIANT` and a `CERASTES_DECREASES` above each loop), and their run
tests. cerastes's M4.6 verifies the bodies as vlibc source files (record 0075 item 15); then the branch reaches `main`.
cerastes's half of each milestone is separate: the driver's include order, the trust rule, the `third_party/vlibc` pin and the encoder. Check
`../cerastes/plan.md` before assuming cerastes reads vlibc's contracts.

The owner's directive (2026-11-03, cerastes questions 121 and 122): vlibc holds complete implementations of the
functions it covers, usable without cerastes and verified as cerastes becomes able to. This amends decision 0030
item 2, which made the malloc family trusted-only.

**Names** (2026-11-04, cerastes question 128 and decision 0048, which replaces question 121's replacement allocator):
every implementation is named `vlibc_<name>` after the standard function it implements (`vlibc_malloc`,
`vlibc_strlen`). vlibc never defines, aliases, interposes or `#define`s a name of the standard library. The standard
names keep their trusted contracts in the shim, and programs that call them run the platform's implementation. A
program that wants vlibc's code calls `vlibc_<name>` and links `libvlibc`. The reasons:
- C23 7.1.3 makes a library outside the implementation that defines `malloc` (or `strlen`) undefined behaviour.
- macOS documents no allocator replacement.
- Two allocators in one process corrupt each other's blocks.

The allocator is cerastes's M4.5d2v, right after M4.5d2a:
- `vlibc_malloc`, `vlibc_calloc`, `vlibc_realloc`, `vlibc_free`, `vlibc_aligned_alloc`, `vlibc_free_sized` and
  `vlibc_free_aligned_sized` (C23 7.24.3);
- a portable C23 core over regions, with pages from `mmap`;
- thread-safe;
- run tests on both platforms with both compilers, with threads and under ASan and UBSan.

There is no malloc zone, no glibc replacement set and no `malloc_type_*` entry point. The contracts stay trusted until
cerastes verifies the core (which needs arrays, pointer arithmetic, predicates and char storage, so after M4.6). The
page glue stays trusted for good.

## Commands

- `scripts/check.sh` configures, builds and tests with both of this platform's CI compilers, in `build/gcc` and
  `build/clang`. `scripts/check.sh clang` (or `gcc`) runs one. Sanitizer configurations: `<cc>-asan` (address and
  undefined, RelWithDebInfo) and `<cc>-tsan` (thread), each in `build/<config>`; `<cc>-bench` is Release with the
  benchmarks. `scripts/check.sh all` runs every configuration this platform supports (macOS: no `gcc-tsan`, Homebrew's gcc-16 has no libtsan). The CMake option is
  `VLIBC_SANITIZE`. The compilers are fixed per platform in the script:
  - Linux: `gcc-16`, and `clang-21` with `-stdlib=libc++` (cerastes's Linux front end reads libc++ 21).
  - macOS: Homebrew's `gcc-16`, and the Command Line Tools' `clang`.
- `<cerastes.h>` comes from `../cerastes/include`. To use another directory, set `VLIBC_CERASTES_INCLUDE_DIR`: as an
  environment variable for `check.sh`, or as a cache variable for CMake.
- To run one test after a first `check.sh`: `cmake --build build/clang && ctest --test-dir build/clang -R 'stdlib\.exit'`.
  Run tests are named `<header>.<case>.<explicit|shim>.<c|cpp>` (`stdlib.vlibc_realloc.shim.cpp`); the stress tests
  are `stdlib.stress.explicit.<c|cpp>` and `stdlib.threads.explicit.<c|cpp>`. A test program also runs by itself, with
  GoogleTest's options: `build/clang/test/stdlib_run.shim.cpp --gtest_filter='stdlib.vlibc_*'`.
- To measure: `scripts/check.sh gcc-bench`, then `build/gcc-bench/bench/string_bench --benchmark_filter=strlen`. ctest
  runs each benchmark program for one iteration only (`bench.<header>_bench`), as a check that it works.
- Header checks are build targets, not ctest tests: a header that fails in any form breaks `cmake --build`. The
  generated translation units are in `build/<compiler>/test/headers/`.
- CI (`.github/workflows/ci.yml`) runs `scripts/check.sh <compiler>` for each compiler on `ubuntu-26.04` (x86-64) and
  `xcode-27` (arm64), the runners cerastes uses. It checks out cerastes's `include/` next to vlibc, at the commit in
  `CERASTES_COMMIT`. Move that commit deliberately, to a commit on cerastes's `main`.

## Testing: GoogleTest and Google Benchmark

These are the defaults (owner, 2026-12-23): every new test is a GoogleTest test and every new benchmark a Google
Benchmark one. Don't write a `main` that dispatches on its argument, a CMake script that checks an exit status, or a
hand-written timing loop.

- **A test is two parts,** because GoogleTest is C++ only and every function must be run from C23 too:
  - The case, `void run_<case>(void)` in `test/<header>_run.c`, in the common subset of C and C++. It is compiled as both
    and declared in `test/<header>_run.h`. It checks with `CHECK(cond)` from `test/check.h`, which records a GoogleTest
    failure at that line and returns from the case.
    For equality use `CHECK_EQ_INT`, `CHECK_EQ_SIZE` (`size_t`) or `CHECK_EQ_PTR`, which also report both values.
  - `TEST(<header>, <case>)` in `test/<header>_test.cpp`, which calls it. ctest finds each `TEST` by itself. A case that
    ends the process is run in `EXPECT_EXIT` (`KilledBySignal(SIGABRT)`, `ExitedWithCode(n)`).
- A new header needs a `vlibc_add_test` line in `test/CMakeLists.txt`, for both forms and both languages.
  `test/test_main.cpp` is the `main` of every test program; don't link `gtest_main`.
- **A benchmark** goes in `bench/<header>_bench.cpp` (C++, found by itself), with the platform's function beside vlibc's.
  Measure only in a `-bench` config.
- **Where the libraries come from:** `cmake/VlibcTestLibraries.cmake` uses an installed package if a probe program links
  with it under this build's compiler and flags, and otherwise fetches the release pinned there by hash (a distribution's
  package uses libstdc++, so it does not link into the Linux Clang configs). Sanitizer configs always fetch, so that the
  library is instrumented. Offline: `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<dir>` and
  `-DFETCHCONTENT_SOURCE_DIR_BENCHMARK=<dir>`. A project that adds vlibc as a subdirectory gets no tests and no fetch.
- The libraries are for `test/` and `bench/` only. Nothing in `include/` or `src/` may depend on them.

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
  - Redeclarations use the C standard's signature with no attributes and no `noexcept`, and (in C++) inside an
    `extern "C" { ... }` under `__cplusplus`: libc++ 18 and 20's `<math.h>` includes `<stdlib.h>` inside its own
    `extern "C++" { ... }`, where a plain redeclaration takes C++ linkage and EDG refuses it after the platform's C one
    (#337; cerastes question 170). A block must not move a tagged line (cerastes cites the lines and columns), so the
    opening three lines replace comment lines. GCC 16 and Clang 21 accept this after glibc 2.43, the macOS SDK, libc++
    and libstdc++. Not even `[[noreturn]]`: in C++
    Clang rejects it when the platform's first declaration has only GNU `__attribute__((__noreturn__))`. "Never
    returns" is written `CERASTES_ENSURES(false)`. The one exception to "no attributes" is cerastes's marker macros
    (`CERASTES_REF_TO_UNINIT` on `malloc` and on `free`'s parameter), which expand to nothing for ordinary compilers.
  - A standard name that a platform defines as a function-like macro is redeclared in parentheses, which no
    function-like macro expands: `void* (memcpy)(...)`. In C the macOS SDK's `<string.h>` makes `memcpy`, `memset` and
    `strcpy` macros whenever `_FORTIFY_SOURCE > 0`, and its `<_types.h>` defaults that to 2. glibc's fortified forms
    are inline functions and need nothing. The header has no `#undef` (cerastes's M4.6, record 0075 item 14, P93 (b):
    glibc declares none of the six with an asm label or a redirect, the parenthesized names cover macOS, and cerastes's
    driver refuses `-D_FORTIFY_SOURCE`), so the Design section's "the shim `#undef`s the macros that select
    `_FORTIFY_SOURCE` forms" does not apply to `<string.h>`.
  - The helper functions that contracts apply (`<string.h>`'s `__vlibc_byte_same` and its neighbours: `CERASTES_PURE`,
    reserved names) are the only function bodies in a header. With an ordinary compiler they are inline functions that
    no program calls.
  - Every identifier in a contract (the arguments of `CERASTES_REQUIRES` and `CERASTES_ENSURES`) is reserved or `NULL`,
    `false` or `true`: parameters are named `__name`, the result binder is `__r`, and the specification functions are
    `cerastes_*` (`cerastes_owns_block`, `cerastes_zeroed`). A program's macro over an ordinary name could otherwise
    change a trusted contract. cerastes's `scripts/vlibc_contracts.py` enforces the rule (decision 0047 item 1).
  - Each trusted declaration is tagged `// cerastes:trusted-contract vlibc: <name> <reason> (C23 <section>)`.
  - `vlibc_<name>` is declared in the header that redeclares `<name>`, after that redeclaration, inside
    `extern "C" { ... }` under `__cplusplus` (no platform declaration gives it C linkage). Its contract is `<name>`'s,
    token for token apart from the name, under its own tag; cerastes's `vlibc_contracts.py` checks the pair (decision
    0048 item 2). A function implemented before its standard name has a contract (`vlibc_realloc` until cerastes's
    M8, decision 0065 items 23 and 24) is declared without one and untagged (decision 0048, question 130).
- `src/` holds the implementations, built as the static library `libvlibc` (CMake target `vlibc::vlibc`; `vlibc::shim`
  links it too). The allocator is `alloc_core.c`, portable C23 that defines the seven public functions and is written to
  be verified by cerastes later (no lock, no atomics, no POSIX, pointers only from `unsigned char *` arithmetic, its
  invariants as comments), over the trusted glue `alloc_glue.h`/`alloc_glue_posix.c` (`mmap`/`munmap`, the page size,
  `errno`, one `pthread_mutex_t`). The glue's functions are named `vlibc_glue_*`: private, declared only in `src/`.
  `string.c` holds the six `<string.h>` functions, written for cerastes to verify: index loops over a `size_t`
  declared before the loop (an annotation is read before the loop's own declarations), each `void*` parameter converted
  once to a plain `char` pointer, no conversion that changes a value (the `unsigned char` of a byte is computed), no
  `return` inside a loop, no call of a platform function, and each loop's invariant as a comment above it and as
  `CERASTES_INVARIANT` and `CERASTES_DECREASES` (nothing in an ordinary compiler). At `-O2` without sanitizers GCC compiles `vlibc_memset` and `vlibc_strlen`, and Clang
  `vlibc_strlen`, to calls of the platform's functions; the Debug and sanitizer configurations run the loops.
- `test/CMakeLists.txt` finds every header in `include/vlibc` by itself. It compiles each one in five forms: alone,
  after the platform header, before it, through the shim, and (C++, libc++) through `<c<name>>`. Run tests for a new
  header's functions are written by hand (see Testing).
  `string_run.<form>.<lang>` is built from two translation units, `string_run.c` and `string_standard.c`, so that the
  header's inline helpers are checked to link from two.

## Code style

The owner's Boost libraries' style (owner, 2026-11-04; the models are `boost/libs/int128`, `decimal` and `charconv`), for
every C and C++ file here, headers and tests included:
- Allman braces everywhere: functions, structures, enumerations, `if`/`else`/`for`/`while`/`do`/`switch` put `{` on a line
  of its own. Every control statement has braces, even around one line. `else` and `else if` start their own line after
  the `}`.
- 4-space indentation, no tabs. In a `switch` the `case` labels are indented one level and their statements another.
  Preprocessor directives inside a function are indented to the code's level, with a blank line around them.
- `*` and `&` belong to the type: `unsigned char* p`, `const char* first`, `void* vlibc_malloc(size_t __size)`; one
  declarator per declaration.
- Unsigned literals carry `U` (`1U << 20U`); C++ initializes with braces (`const std::uint64_t lo {a & UINT32_MAX};`).
- `if (`, `for (`, `while (`, `switch (` with a space; none between a function's name and `(`. Lines up to about 120
  columns.

## Requirements for every function

- **Languages:** each function compiles and behaves the same as C23 and as C++20. Headers are written in the common
  subset of the two and declare each function with the C standard's signature.
- **CI:** each function builds and runs in CI on Linux x86-64 and on macOS arm64, with GCC and with Clang on both.
  Don't rely on declarations specific to the Apple SDK or to glibc unless the other platform has its own path. On
  macOS, `gcc` and `g++` are Apple Clang, so GCC has to be invoked by its versioned name (`gcc-16`).
  Decision 0030 item 5 adds that CI compiles every header with Clang and GCC, as C23 and as C++20, with
  `-Wall -Wextra -Werror`; CMake applies those flags to everything vlibc compiles. Once cerastes can verify the
  implementations (after its M4.6), CI also verifies them with the cerastes commit it names. cerastes's runners and toolchain pins, which vlibc follows,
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
  `free` (declared, from cerastes M4.5d2a), `realloc` (from M8, cerastes decision 0065 items 23 and 24), `abort`, `exit` and `_Exit`. Functions that can be
  written in C (`strlen`, `memcpy`, `memcmp`, `strcmp` and their neighbours) get verified implementations in `src/`,
  named `vlibc_strlen`, `vlibc_memcpy` and so on, with the standard names' contracts. Those are built as `libvlibc`,
  which users may link. A program that calls the standard name gets the platform's implementation under the same
  contract. The malloc family also gets implementations (`vlibc_malloc` and the rest, M4.5d2v, above), trusted until
  cerastes can verify them. `src/` defines only `vlibc_` names.
- **Two ways in.**
  - Users can write `#include <vlibc/stdlib.h>` explicitly. With an ordinary compiler it forwards to the platform's
    declarations.
  - In verify mode the cerastes driver puts a shim directory first on the system include path (`--sys_include`), so
    a bare `#include <stdlib.h>` reaches vlibc.
  - Each shim has its own include guard and does `#include_next <stdlib.h>`. It then redeclares the functions with
    their contracts *after* the system declaration. In C++ the redeclarations are inside `extern "C"` (see above).
  - The shim `#undef`s the macros that select `_FORTIFY_SOURCE` forms such as `__builtin___memcpy_chk`. (Not for
    `<string.h>`: no `#undef`, the parenthesized names instead; see Layout.)
- **Trust.** cerastes treats vlibc's directories as a library class, decided by path. They are not system
  directories, so inline helpers, predicates and pure functions in vlibc headers are verified like user code.
  - The names vlibc covers are reserved, and so are the `vlibc_` names it declares with a contract. Their contract
    must come from vlibc.
  - A block from `vlibc_malloc` is freed with `vlibc_free`, and a block from `malloc` with `free`. cerastes tells
    the two heaps apart (decision 0050, question 129).
  - "Does not return" must come from vlibc's declaration (`ensures(false)` or `[[noreturn]]`), never from the SDK's
    attributes.
  - Every trusted contract has a must-fail test in cerastes, and each move of the submodule pin is audited. Changing
    a trusted contract here is a soundness change on the cerastes side.
- **What vlibc never holds:** contracts for functions that cerastes rejects for other reasons. These are variadic
  functions such as `printf` (decision 0012), floating point and locales. They stay out until the cerastes milestone
  that lifts the rejection.

**The allocator** (M4.5d2v, cerastes decision 0050). A 16-byte header before every block (size, offset to its storage,
class, alignment code, live/freed state); power-of-two classes from 32 B to 32 KiB carved from 1 MiB regions with a LIFO
free list per class (regions are never returned to the system); anything larger in a mapping of its own, unmapped when
freed. Every result is 16-aligned. One global mutex in the glue orders every call (C23 7.24.3p2). The choices where C23
leaves one: a zero size gives a unique block; `vlibc_realloc(p, 0)` returns NULL with `EINVAL` and frees nothing;
`vlibc_aligned_alloc` takes every power of two up to 2^30 and returns NULL with `EINVAL` for any other alignment; lack of
memory is NULL with `ENOMEM` (POSIX.1-2024); the frees leave `errno` unchanged; `vlibc_free_sized` and
`vlibc_free_aligned_sized` abort on a size or alignment that is not the block's, and the frees abort on a block they can
tell is already free. No `pthread_atfork`: after `fork` in a threaded process POSIX allows only async-signal-safe calls.
cerastes tells vlibc's blocks from the platform's (`free(vlibc_malloc(n))` is `invalid-free`) and rejects
`vlibc_malloc`/`vlibc_calloc` in C++ until its M7 (C++20 creates objects only in what `std::malloc` and its family
return).

The milestones that fill vlibc are in `../cerastes/plan.md`:

- M4.5d1: the layout, the license, CI, the pin, both include paths, and `abort`/`exit`/`_Exit` moved out of the
  encoder's table.
- M4.5d2a: the contracts of `malloc`, `calloc` and `free` (the heap in the encoder); M4.5d2v: the allocator under
  `vlibc_` names (decision 0048); M4.5d2b: owning locals, globals and fields.
- M4.6: `<string.h>`'s contracts on `strlen`, `memcpy`, `memcmp`, `strcmp`, `strcpy` and `memset` (the owner's
  answer 584), and their implementations `vlibc_strlen`, `vlibc_memcpy`, `vlibc_memcmp`, `vlibc_strcmp`,
  `vlibc_strcpy` and `vlibc_memset` in `src/string.c`.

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
