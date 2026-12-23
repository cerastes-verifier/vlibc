# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# vlibc_require_googletest() and vlibc_require_benchmark(): make GTest::gtest and benchmark::benchmark available in the
# caller's directory.  An installed package is used when it links with this build's compiler and flags; otherwise the
# release pinned below is fetched and built with them.  "Installed" is not enough: a distribution's package is built
# against libstdc++ and does not link into the Clang configuration, which uses libc++.  A sanitizer build always fetches,
# so that the library is instrumented like the rest of the program.
#
# To build without a network, point FETCHCONTENT_SOURCE_DIR_GOOGLETEST and FETCHCONTENT_SOURCE_DIR_BENCHMARK at unpacked
# sources.  Change a pinned release and its hash together.
include(FetchContent)

# vlibc_probe_installed(<result> <package> <version> <target> <source>): <result> is true if an installed <package>
# links <source>.  The probe is a project of its own, so a package that is found but unusable leaves no targets here.
function(vlibc_probe_installed result package version target source)
  set(${result} FALSE PARENT_SCOPE)
  if(VLIBC_SANITIZE)
    message(STATUS "${package}: a sanitizer build uses the fetched release")
    return()
  endif()
  # A PROJECT try_compile takes nothing from this build by itself: -stdlib=libc++ is in CMAKE_CXX_FLAGS.
  try_compile(usable
              PROJECT vlibc_probe
              SOURCE_DIR "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/probe"
              BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/probe_${package}"
              NO_CACHE
              CMAKE_FLAGS "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}" "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}"
                          "-DCMAKE_EXE_LINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
                          "-DPROBE_PACKAGE=${package}" "-DPROBE_VERSION=${version}" "-DPROBE_TARGET=${target}"
                          "-DPROBE_SOURCE=${source}" "-D${package}_DIR=${${package}_DIR}"
                          "-DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}")
  if(usable)
    message(STATUS "${package}: using the installed package")
  else()
    message(STATUS "${package}: no installed package links with this build; using the fetched release")
  endif()
  set(${result} ${usable} PARENT_SCOPE)
endfunction()

# vlibc's -Wall -Wextra -Werror are for vlibc's code, not for a fetched library's.
function(vlibc_silence)
  foreach(target IN LISTS ARGN)
    target_compile_options(${target} PRIVATE -w)
  endforeach()
endfunction()

macro(vlibc_require_googletest)
  vlibc_probe_installed(vlibc_gtest_installed GTest 1.14 GTest::gtest gtest.cpp)
  if(vlibc_gtest_installed)
    find_package(GTest 1.14 CONFIG REQUIRED)
  else()
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
                         URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
                         URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
                         EXCLUDE_FROM_ALL SYSTEM)
    FetchContent_MakeAvailable(googletest)
    vlibc_silence(gtest)
  endif()
endmacro()

macro(vlibc_require_benchmark)
  vlibc_probe_installed(vlibc_benchmark_installed benchmark 1.8 benchmark::benchmark benchmark.cpp)
  if(vlibc_benchmark_installed)
    find_package(benchmark 1.8 CONFIG REQUIRED)
  else()
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(benchmark
                         URL https://github.com/google/benchmark/archive/refs/tags/v1.9.5.tar.gz
                         URL_HASH SHA256=9631341c82bac4a288bef951f8b26b41f69021794184ece969f8473977eaa340
                         EXCLUDE_FROM_ALL SYSTEM)
    FetchContent_MakeAvailable(benchmark)
    vlibc_silence(benchmark benchmark_main)
  endif()
endmacro()
