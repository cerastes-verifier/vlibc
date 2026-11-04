#!/bin/sh
# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# scripts/check.sh [config]...
# Configures, builds and tests vlibc in build/<config> for each config named (gcc and clang when none is named).
# A config is a compiler, optionally with a sanitizer suffix:
#   gcc, clang          Debug, no sanitizer;
#   gcc-asan, clang-asan   RelWithDebInfo with -fsanitize=address,undefined (VLIBC_SANITIZE);
#   gcc-tsan, clang-tsan   RelWithDebInfo with -fsanitize=thread;
#   all                 every config this platform supports.
# The compilers are the ones CI uses on this platform:
#   Linux x86-64:  gcc-16/g++-16, and clang-21/clang++-21 over libc++ (cerastes's Linux front end reads libc++ 21);
#   macOS arm64:   gcc-16/g++-16 (Homebrew), and the Command Line Tools' clang/clang++.
# Homebrew's gcc-16 has no ThreadSanitizer runtime, so macOS has no gcc-tsan: the script refuses it.  Its AddressSanitizer
# runs a trivial program on arm64 macOS (checked 2026-11-04), so gcc-asan there is the full address,undefined.
# <cerastes.h> comes from ../cerastes/include unless VLIBC_CERASTES_INCLUDE_DIR names another directory.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)

# check <config> <cc> <cxx> <cxxflags> <build type> <sanitize list>
check() {
  name=$1 cc=$2 cxx=$3 cxxflags=$4 type=$5 sanitize=$6
  echo "== $name: $("$cc" --version | head -n 1)"
  set -- -S "$root" -B "$root/build/$name" -DCMAKE_BUILD_TYPE="$type" \
    -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" -DCMAKE_CXX_FLAGS="$cxxflags" \
    -DVLIBC_SANITIZE="$sanitize"
  if [ -n "${VLIBC_CERASTES_INCLUDE_DIR:-}" ]; then
    set -- "$@" -DVLIBC_CERASTES_INCLUDE_DIR="$VLIBC_CERASTES_INCLUDE_DIR"
  fi
  cmake "$@"
  cmake --build "$root/build/$name" --parallel
  ctest --test-dir "$root/build/$name" --output-on-failure
}

# run_config <compiler> <sanitizer: none|asan|tsan>
run_config() {
  compiler=$1 san=$2
  case $san in
    none) name=$compiler type=Debug sanitize= ;;
    asan) name=$compiler-asan type=RelWithDebInfo sanitize=address,undefined ;;
    tsan) name=$compiler-tsan type=RelWithDebInfo sanitize=thread ;;
  esac
  if [ "$(uname -s)/$compiler/$san" = "Darwin/gcc/tsan" ]; then
    echo "check.sh: gcc-tsan is not available on macOS: Homebrew's gcc-16 has no libtsan (use clang-tsan)" >&2
    exit 2
  fi
  case "$(uname -s)/$compiler" in
    Linux/gcc)    check "$name" gcc-16 g++-16 "" "$type" "$sanitize" ;;
    Linux/clang)  check "$name" clang-21 clang++-21 -stdlib=libc++ "$type" "$sanitize" ;;
    Darwin/gcc)   check "$name" gcc-16 g++-16 "" "$type" "$sanitize" ;;
    Darwin/clang) check "$name" clang clang++ "" "$type" "$sanitize" ;;
    *) echo "check.sh: no compiler '$compiler' on $(uname -s) (gcc or clang)" >&2; exit 2 ;;
  esac
}

if [ $# -eq 0 ]; then
  set -- gcc clang
fi
for config in "$@"; do
  case $config in
    all)
      run_config gcc none; run_config clang none
      run_config gcc asan; run_config clang asan
      if [ "$(uname -s)" != Darwin ]; then run_config gcc tsan; fi
      run_config clang tsan
      ;;
    gcc|clang) run_config "$config" none ;;
    gcc-asan|clang-asan) run_config "${config%-asan}" asan ;;
    gcc-tsan|clang-tsan) run_config "${config%-tsan}" tsan ;;
    *) echo "check.sh: unknown config '$config' (gcc, clang, gcc-asan, clang-asan, gcc-tsan, clang-tsan or all)" >&2; exit 2 ;;
  esac
done
