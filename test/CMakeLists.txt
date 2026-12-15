# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# Two kinds of check:
# - Every header in include/vlibc compiles as C23 and as C++20 (cerastes decision 0030 item 5): on its own, after and
#   before the platform's header, and through the shim directory, where a bare #include must reach vlibc's header.
#   These are build targets: a header that fails breaks the build.
# - Programs call each function and ctest checks how they end (expect_end.cmake).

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

# vlibc_expect_end(<test> <program> <argument> <end>): <end> is an exit status, or `abort` for SIGABRT.  The sanitizer
# runtimes read their options from the environment: a stack trace for undefined behaviour, and a ThreadSanitizer report
# ends the program (the configs of scripts/check.sh with VLIBC_SANITIZE).  TIMEOUT: the stress runs take seconds, a hang
# (a deadlocked lock) must not take CI's minutes.
function(vlibc_expect_end test program argument end)
  add_test(NAME "${test}"
           COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:${program}>" "-DARGUMENT=${argument}"
                   "-DEXPECTED=${end}" -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_end.cmake")
  set_tests_properties("${test}" PROPERTIES
                       ENVIRONMENT "UBSAN_OPTIONS=print_stacktrace=1;TSAN_OPTIONS=halt_on_error=1"
                       TIMEOUT 120)
endfunction()

# <stdlib.h>: each program is built from stdlib_run.c as C and as C++, through <vlibc/stdlib.h> and through the shim.
configure_file(stdlib_run.c stdlib_run.cpp COPYONLY)
foreach(lang IN ITEMS c cpp)
  if(lang STREQUAL "c")
    set(source stdlib_run.c)
  else()
    set(source "${CMAKE_CURRENT_BINARY_DIR}/stdlib_run.cpp")
  endif()
  foreach(form IN ITEMS explicit shim)
    set(program "stdlib_run.${form}.${lang}")
    add_executable("${program}" "${source}")
    if(form STREQUAL "shim")
      target_link_libraries("${program}" PRIVATE vlibc_shim)
      target_compile_definitions("${program}" PRIVATE VLIBC_TEST_SHIM)
    else()
      target_link_libraries("${program}" PRIVATE vlibc)
    endif()
    vlibc_expect_end("stdlib.abort.${form}.${lang}" "${program}" abort abort)
    vlibc_expect_end("stdlib.exit.${form}.${lang}" "${program}" exit 3)
    vlibc_expect_end("stdlib._Exit.${form}.${lang}" "${program}" _Exit 4)
    vlibc_expect_end("stdlib.malloc.${form}.${lang}" "${program}" malloc 0)
    vlibc_expect_end("stdlib.calloc.${form}.${lang}" "${program}" calloc 0)
    vlibc_expect_end("stdlib.free.${form}.${lang}" "${program}" free_null 0)
    # vlibc's allocator (cerastes decision 0048): every function, and the misuse that aborts.
    foreach(function IN ITEMS malloc calloc realloc aligned_alloc free free_sized free_aligned_sized)
      vlibc_expect_end("stdlib.vlibc_${function}.${form}.${lang}" "${program}" "vlibc_${function}" 0)
    endforeach()
    foreach(misuse IN ITEMS free_twice free_sized_wrong free_aligned_sized_wrong free_aligned_sized_wrong_size
                            free_sized_aligned)
      vlibc_expect_end("stdlib.vlibc_${misuse}.${form}.${lang}" "${program}" "vlibc_${misuse}" abort)
    endforeach()
    # The allocator releases its lock before it aborts: a SIGABRT handler that allocates ends the program with status 7.
    vlibc_expect_end("stdlib.vlibc_abort_handler.${form}.${lang}" "${program}" vlibc_abort_handler 7)
  endforeach()
endforeach()

# The allocator under load (explicit form only): `stress` is one thread against a shadow model of 4096 blocks; `threads`
# is 8 threads, each with its own blocks, one in eight operations handing a block to another thread through a mailbox
# (stdlib_stress.c).  Linked with Threads::Threads for pthread_create and the mailbox's mutex.
configure_file(stdlib_stress.c stdlib_stress.cpp COPYONLY)
foreach(lang IN ITEMS c cpp)
  if(lang STREQUAL "c")
    set(source stdlib_stress.c)
  else()
    set(source "${CMAKE_CURRENT_BINARY_DIR}/stdlib_stress.cpp")
  endif()
  set(program "stdlib_stress.explicit.${lang}")
  add_executable("${program}" "${source}")
  target_link_libraries("${program}" PRIVATE vlibc Threads::Threads)
  foreach(case IN ITEMS stress threads)
    vlibc_expect_end("stdlib.${case}.explicit.${lang}" "${program}" "${case}" 0)
  endforeach()
endforeach()

# <string.h>: each program is built from string_run.c and string_standard.c (a second translation unit that includes the
# header too, and calls the standard names) as C and as C++, through <vlibc/string.h> and through the shim.  The cases
# are vlibc's six implementations and `standard`.
configure_file(string_run.c string_run.cpp COPYONLY)
configure_file(string_standard.c string_standard.cpp COPYONLY)
foreach(lang IN ITEMS c cpp)
  if(lang STREQUAL "c")
    set(sources string_run.c string_standard.c)
  else()
    set(sources "${CMAKE_CURRENT_BINARY_DIR}/string_run.cpp" "${CMAKE_CURRENT_BINARY_DIR}/string_standard.cpp")
  endif()
  foreach(form IN ITEMS explicit shim)
    set(program "string_run.${form}.${lang}")
    add_executable("${program}" ${sources})
    if(form STREQUAL "shim")
      target_link_libraries("${program}" PRIVATE vlibc_shim)
      target_compile_definitions("${program}" PRIVATE VLIBC_TEST_SHIM)
    else()
      target_link_libraries("${program}" PRIVATE vlibc)
    endif()
    foreach(function IN ITEMS strlen memcpy memcmp strcmp strcpy memset)
      vlibc_expect_end("string.vlibc_${function}.${form}.${lang}" "${program}" "vlibc_${function}" 0)
    endforeach()
    vlibc_expect_end("string.standard.${form}.${lang}" "${program}" standard 0)
  endforeach()
endforeach()
