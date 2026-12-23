# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# Two kinds of check:
# - Every header in include/vlibc compiles as C23 and as C++20 (cerastes decision 0030 item 5): on its own, after and
#   before the platform's header, and through the shim directory, where a bare #include must reach vlibc's header.
#   These are build targets: a header that fails breaks the build.
# - GoogleTest programs call each function.  The cases are compiled as C and as C++ (<header>_run.c); the TEST()s that run
#   them are C++ (<header>_test.cpp).

# One translation unit per form, header and language, written into the build tree.
set(form_alone [=[
#include <vlibc/@header@>
#ifndef @guard@
#  error "<vlibc/@header@> does not define @guard@"
#endif
]=])
set(form_system_first [=[
#include <@header@>
#include <vlibc/@header@>
]=])
set(form_vlibc_first [=[
#include <vlibc/@header@>
#include <@header@>
]=])
# With the shim directory first, <@header@> is vlibc's header; <vlibc/@header@> is then the same file again.
set(form_shim [=[
#include <@header@>
#ifndef @guard@
#  error "<@header@> did not reach vlibc's shim"
#endif
#include <vlibc/@header@>
]=])
# libc++'s C++ headers include the C header by its bare name, so they load the shim (P55); libstdc++'s use
# #include_next, which starts after the shim directory.
set(form_shim_cxx_wrapper [=[
#if __has_include(<c@stem@>)
#  include <c@stem@>
#  if defined(_LIBCPP_VERSION) && !defined(@guard@)
#    error "libc++'s <c@stem@> did not reach vlibc's shim"
#  endif
#endif
]=])

set(explicit_sources)
set(shim_sources)
file(GLOB headers CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/include/vlibc/*.h")
foreach(path IN LISTS headers)
  cmake_path(GET path FILENAME header)
  cmake_path(GET path STEM stem)
  string(TOUPPER "VLIBC_${stem}_H" guard)
  foreach(form IN ITEMS alone system_first vlibc_first shim shim_cxx_wrapper)
    foreach(lang IN ITEMS c cpp)
      if(form STREQUAL "shim_cxx_wrapper" AND lang STREQUAL "c")
        continue()
      endif()
      set(source "${CMAKE_CURRENT_BINARY_DIR}/headers/${stem}.${form}.${lang}")
      file(CONFIGURE OUTPUT "${source}" CONTENT "${form_${form}}" @ONLY)
      if(form MATCHES "^shim")
        list(APPEND shim_sources "${source}")
      else()
        list(APPEND explicit_sources "${source}")
      endif()
    endforeach()
  endforeach()
endforeach()

add_library(vlibc_headers OBJECT ${explicit_sources})
target_link_libraries(vlibc_headers PRIVATE vlibc)
add_library(vlibc_headers_shim OBJECT ${shim_sources})
target_link_libraries(vlibc_headers_shim PRIVATE vlibc_shim)

include(GoogleTest)
vlibc_require_googletest()

# test_main.cpp, once for every test program.
add_library(vlibc_test_main STATIC test_main.cpp)
target_include_directories(vlibc_test_main PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(vlibc_test_main PUBLIC GTest::gtest)

# vlibc_add_test(<program> FORM <explicit|shim> LANG <c|cpp> TESTS <file.cpp> CASES <file.c>...): the program
# <program>.<form>.<lang>, whose cases are compiled as <lang>, and a ctest test <suite>.<name>.<form>.<lang> for each
# TEST(<suite>, <name>) in <file.cpp>.  Each ctest test is a process of its own.  A new TEST() needs no change here.
#
# The sanitizer runtimes read their options from the environment: a stack trace for undefined behaviour, and a
# ThreadSanitizer report ends the program (the configs of scripts/check.sh with VLIBC_SANITIZE).  TIMEOUT: the stress runs
# take seconds, a hang (a deadlocked lock) must not take CI's minutes.
function(vlibc_add_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "FORM;LANG;TESTS" "CASES")
  set(program "${name}.${arg_FORM}.${arg_LANG}")
  set(sources)
  foreach(case IN LISTS arg_CASES)
    if(arg_LANG STREQUAL "cpp")
      cmake_path(GET case STEM stem)
      configure_file("${case}" "${stem}.cpp" COPYONLY)
      set(case "${CMAKE_CURRENT_BINARY_DIR}/${stem}.cpp")
    endif()
    list(APPEND sources "${case}")
  endforeach()
  add_executable("${program}" "${arg_TESTS}" ${sources})
  target_link_libraries("${program}" PRIVATE vlibc_test_main Threads::Threads)
  if(arg_FORM STREQUAL "shim")
    target_link_libraries("${program}" PRIVATE vlibc_shim)
    target_compile_definitions("${program}" PRIVATE VLIBC_TEST_SHIM)
  else()
    target_link_libraries("${program}" PRIVATE vlibc)
  endif()
  gtest_discover_tests("${program}"
                       TEST_SUFFIX ".${arg_FORM}.${arg_LANG}"
                       DISCOVERY_MODE PRE_TEST
                       DISCOVERY_TIMEOUT 60
                       PROPERTIES TIMEOUT 120
                                  ENVIRONMENT "UBSAN_OPTIONS=print_stacktrace=1\\;TSAN_OPTIONS=halt_on_error=1")
endfunction()

# string_run.c and string_standard.c are two translation units that include the header, so its inline helpers are checked
# to link from two.  The allocator under load (stdlib_stress.c) runs in the explicit form only.
foreach(lang IN ITEMS c cpp)
  foreach(form IN ITEMS explicit shim)
    vlibc_add_test(stdlib_run FORM ${form} LANG ${lang} TESTS stdlib_test.cpp CASES stdlib_run.c)
    vlibc_add_test(string_run FORM ${form} LANG ${lang} TESTS string_test.cpp CASES string_run.c string_standard.c)
  endforeach()
  vlibc_add_test(stdlib_stress FORM explicit LANG ${lang} TESTS stress_test.cpp CASES stdlib_stress.c)
endforeach()
