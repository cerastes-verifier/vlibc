# Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
# SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
#
# cmake -DPROGRAM=<path> -DARGUMENT=<arg> -DEXPECTED=<end> -P expect_end.cmake
# Runs PROGRAM with ARGUMENT and fails unless it ends as EXPECTED: an exit status, or `abort` for SIGABRT (which
# execute_process reports as "Subprocess aborted").
execute_process(COMMAND "${PROGRAM}" "${ARGUMENT}" RESULT_VARIABLE result)
if(EXPECTED STREQUAL "abort")
  set(wanted "Subprocess aborted")
else()
  set(wanted "${EXPECTED}")
endif()
if(NOT result STREQUAL wanted)
  message(FATAL_ERROR "${PROGRAM} ${ARGUMENT}: ended with \"${result}\", expected \"${wanted}\"")
endif()
