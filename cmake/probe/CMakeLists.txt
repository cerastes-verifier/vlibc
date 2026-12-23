# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# Links one program with an installed package; ../VlibcTestLibraries.cmake runs this through try_compile.
cmake_minimum_required(VERSION 3.25)
project(vlibc_probe LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(${PROBE_PACKAGE} ${PROBE_VERSION} CONFIG QUIET)
if(NOT ${PROBE_PACKAGE}_FOUND)
  # An error while configuring would be the outer project's error too; a failed build is only a "no".
  add_custom_target(not_installed ALL COMMAND "${CMAKE_COMMAND}" -E false)
  return()
endif()
add_executable(probe ${PROBE_SOURCE})
target_link_libraries(probe PRIVATE ${PROBE_TARGET})
