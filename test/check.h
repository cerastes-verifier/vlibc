// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The checks of the test cases, which are compiled as C and as C++.  GoogleTest is C++ only, so a case reports a failure
// through functions with C linkage that test_main.cpp defines over ADD_FAILURE_AT.  Each check is used in a function that
// returns void: a failure is recorded and leaves the function.
//
//   CHECK(cond)            any condition; a failure shows the expression;
//   CHECK_EQ_INT(a, b)     two integers of any type except size_t (int, errno, a byte);
//   CHECK_EQ_SIZE(a, b)    two size_t values;
//   CHECK_EQ_PTR(a, b)     two object pointers.
//
// The CHECK_EQ forms evaluate each argument once, and a failure shows both expressions and both values.

#ifndef VLIBC_TEST_CHECK_H
#define VLIBC_TEST_CHECK_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Records a failure of the running GoogleTest test, and returns.
void vlibc_test_fail(const char* file, int line, const char* what);

// Each returns whether a equals b, and if not records a failure with both expressions and values.
bool vlibc_test_eq_int(const char* file, int line, const char* a_text, const char* b_text, long long a, long long b);
bool vlibc_test_eq_size(const char* file, int line, const char* a_text, const char* b_text, size_t a, size_t b);
bool vlibc_test_eq_ptr(const char* file, int line, const char* a_text, const char* b_text, const void* a,
                       const void* b);

#ifdef __cplusplus
}
#endif

#define CHECK(cond)                                     \
    do                                                  \
    {                                                   \
        if (!(cond))                                    \
        {                                               \
            vlibc_test_fail(__FILE__, __LINE__, #cond); \
            return;                                     \
        }                                               \
    } while (0)

#define CHECK_EQ_INT(a, b)                                            \
    do                                                                \
    {                                                                 \
        if (!vlibc_test_eq_int(__FILE__, __LINE__, #a, #b, (a), (b))) \
        {                                                             \
            return;                                                   \
        }                                                             \
    } while (0)

#define CHECK_EQ_SIZE(a, b)                                            \
    do                                                                 \
    {                                                                  \
        if (!vlibc_test_eq_size(__FILE__, __LINE__, #a, #b, (a), (b))) \
        {                                                              \
            return;                                                    \
        }                                                              \
    } while (0)

#define CHECK_EQ_PTR(a, b)                                            \
    do                                                                \
    {                                                                 \
        if (!vlibc_test_eq_ptr(__FILE__, __LINE__, #a, #b, (a), (b))) \
        {                                                             \
            return;                                                   \
        }                                                             \
    } while (0)

#endif  // VLIBC_TEST_CHECK_H
