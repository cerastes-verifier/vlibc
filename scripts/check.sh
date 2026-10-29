#!/bin/sh
# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# scripts/check.sh [gcc|clang]...
# Configures, builds and tests vlibc with each named compiler (both when none is named), in build/<compiler>, with the
# compilers CI uses on this platform:
#   Linux x86-64:  gcc-16/g++-16, and clang-21/clang++-21 over libc++ (cerastes's Linux front end reads libc++ 21);
#   macOS arm64:   gcc-16/g++-16 (Homebrew), and the Command Line Tools' clang/clang++.
# <cerastes.h> comes from ../cerastes/include unless VLIBC_CERASTES_INCLUDE_DIR names another directory.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)

check() {
  name=$1 cc=$2 cxx=$3 cxxflags=$4
  echo "== $name: $("$cc" --version | head -n 1)"
  set -- -S "$root" -B "$root/build/$name" -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" -DCMAKE_CXX_FLAGS="$cxxflags"
  if [ -n "${VLIBC_CERASTES_INCLUDE_DIR:-}" ]; then
    set -- "$@" -DVLIBC_CERASTES_INCLUDE_DIR="$VLIBC_CERASTES_INCLUDE_DIR"
  fi
  cmake "$@"
  cmake --build "$root/build/$name" --parallel
  ctest --test-dir "$root/build/$name" --output-on-failure
}

if [ $# -eq 0 ]; then
  set -- gcc clang
fi
for compiler in "$@"; do
  case "$(uname -s)/$compiler" in
    Linux/gcc)    check gcc gcc-16 g++-16 "" ;;
    Linux/clang)  check clang clang-21 clang++-21 -stdlib=libc++ ;;
    Darwin/gcc)   check gcc gcc-16 g++-16 "" ;;
    Darwin/clang) check clang clang clang++ "" ;;
    *) echo "check.sh: no compiler '$compiler' on $(uname -s) (gcc or clang)" >&2; exit 2 ;;
  esac
done
