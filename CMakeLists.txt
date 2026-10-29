# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# vlibc: the C library's headers with cerastes contracts, and (from cerastes's M4.6) verified implementations
# (cerastes decision 0030).  Two interface targets:
# - vlibc::vlibc for `#include <vlibc/stdlib.h>` (include/ on the path);
# - vlibc::shim, which also puts include/vlibc first, so a bare `#include <stdlib.h>` reaches vlibc's header.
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

add_library(vlibc INTERFACE)
add_library(vlibc::vlibc ALIAS vlibc)
target_include_directories(vlibc INTERFACE "${PROJECT_SOURCE_DIR}/include" "${VLIBC_CERASTES_INCLUDE_DIR}")
target_compile_features(vlibc INTERFACE c_std_23 cxx_std_20)

add_library(vlibc_shim INTERFACE)
add_library(vlibc::shim ALIAS vlibc_shim)
target_include_directories(vlibc_shim BEFORE INTERFACE "${PROJECT_SOURCE_DIR}/include/vlibc")
target_link_libraries(vlibc_shim INTERFACE vlibc)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(test)
endif()
