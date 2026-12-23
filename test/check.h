// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// CHECK for the test cases, which are compiled as C and as C++.  GoogleTest is C++ only, so a case reports a failure
// through a function with C linkage that test_main.cpp defines over ADD_FAILURE_AT.

#ifndef VLIBC_TEST_CHECK_H
#define VLIBC_TEST_CHECK_H

#ifdef __cplusplus
extern "C" {
#endif

// Records a failure of the running GoogleTest test, and returns.
void vlibc_test_fail(const char* file, int line, const char* what);

#ifdef __cplusplus
}
#endif

// In a function that returns void: records a failure and leaves the function.
#define CHECK(cond)                                     \
    do                                                  \
    {                                                   \
        if (!(cond))                                    \
        {                                               \
            vlibc_test_fail(__FILE__, __LINE__, #cond); \
            return;                                     \
        }                                               \
    } while (0)

#endif  // VLIBC_TEST_CHECK_H
