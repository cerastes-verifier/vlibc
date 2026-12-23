# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# vlibc: the C library's headers with cerastes contracts, and implementations under vlibc_ names (cerastes decisions
# 0030 and 0048).  Two targets:
# - vlibc::vlibc, the static library libvlibc (the allocator, from cerastes's M4.5d2v, and the <string.h> functions,
#   from M4.6) with `#include <vlibc/stdlib.h>` and `#include <vlibc/string.h>` (include/ on the path);
# - vlibc::shim, an interface target that also puts include/vlibc first, so a bare `#include <stdlib.h>` reaches
#   vlibc's header, and links libvlibc.
# Both put <cerastes.h> on the path from VLIBC_CERASTES_INCLUDE_DIR; vlibc never copies it (0030 item 1).
cmake_minimum_required(VERSION 3.25)
project(vlibc LANGUAGES C CXX)

set(VLIBC_CERASTES_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/../cerastes/include"
    CACHE PATH "The directory that holds <cerastes.h> (cerastes's include/)")
if(NOT EXISTS "${VLIBC_CERASTES_INCLUDE_DIR}/cerastes.h")
  message(FATAL_ERROR "<cerastes.h> is not in VLIBC_CERASTES_INCLUDE_DIR (${VLIBC_CERASTES_INCLUDE_DIR}): check out "
                      "cerastes next to vlibc, or pass -DVLIBC_CERASTES_INCLUDE_DIR=<cerastes>/include")
endif()

if(NOT CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" OR
   NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
  message(FATAL_ERROR "vlibc supports GCC and Clang only (C: ${CMAKE_C_COMPILER_ID}, C++: ${CMAKE_CXX_COMPILER_ID})")
endif()

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Decision 0030 item 5's flags, for every file vlibc compiles.
add_compile_options(-Wall -Wextra -Werror)

# Sanitizers for everything vlibc builds and links (scripts/check.sh's <compiler>-asan and <compiler>-tsan configs):
# "" (none), "address,undefined" or "thread".
set(VLIBC_SANITIZE "" CACHE STRING "-fsanitize= list for every target: empty, address,undefined or thread")
if(VLIBC_SANITIZE)
  add_compile_options(-fsanitize=${VLIBC_SANITIZE} -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${VLIBC_SANITIZE})
endif()

find_package(Threads REQUIRED)

# libvlibc: the implementations (cerastes M4.5d2v: the allocator; M4.6: the <string.h> functions).  alloc_core.c and
# string.c are portable C23; alloc_glue_posix.c is the trusted POSIX glue (lock, errno, mmap).  Compiled as C and linked
# by C and C++ programs alike.
add_library(vlibc STATIC src/alloc_core.c src/alloc_glue_posix.c src/string.c)
add_library(vlibc::vlibc ALIAS vlibc)
target_include_directories(vlibc PUBLIC "${PROJECT_SOURCE_DIR}/include" "${VLIBC_CERASTES_INCLUDE_DIR}")
target_compile_features(vlibc PUBLIC c_std_23 cxx_std_20)
target_link_libraries(vlibc PRIVATE Threads::Threads)
set_target_properties(vlibc PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(vlibc_shim INTERFACE)
add_library(vlibc::shim ALIAS vlibc_shim)
target_include_directories(vlibc_shim BEFORE INTERFACE "${PROJECT_SOURCE_DIR}/include/vlibc")
target_link_libraries(vlibc_shim INTERFACE vlibc)

# Tests (GoogleTest) and benchmarks (Google Benchmark) are for vlibc's own builds: a project that adds vlibc as a
# subdirectory gets neither, and fetches nothing.
if(PROJECT_IS_TOP_LEVEL)
  option(VLIBC_BENCHMARKS "Build the benchmarks in bench/ (scripts/check.sh's <compiler>-bench configs)" OFF)
  include(CTest)
  include(cmake/VlibcTestLibraries.cmake)
  if(BUILD_TESTING)
    add_subdirectory(test)
  endif()
  if(VLIBC_BENCHMARKS)
    add_subdirectory(bench)
  endif()
endif()
