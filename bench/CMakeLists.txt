# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# Google Benchmark programs, one per header: <header>_bench, from <header>_bench.cpp.  Each measures the vlibc_ functions
# beside the platform's.  Measure in a Release build (scripts/check.sh's <compiler>-bench configs).  ctest runs each
# program for one iteration per benchmark, which checks only that it works.
vlibc_require_benchmark()

file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*_bench.cpp")
foreach(source IN LISTS sources)
  cmake_path(GET source STEM program)
  add_executable("${program}" "${source}")
  target_link_libraries("${program}" PRIVATE vlibc benchmark::benchmark_main)
  add_test(NAME "bench.${program}" COMMAND "${program}" --benchmark_min_time=1x)
  set_tests_properties("bench.${program}" PROPERTIES TIMEOUT 120)
endforeach()
