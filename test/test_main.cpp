// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// main for every test program, and the C entry points through which the cases report failures (check.h).

#include "check.h"

#include <gtest/gtest.h>

namespace {

template <typename T>
bool check_equal(const char* file, int line, const char* a_text, const char* b_text, T a, T b)
{
    if (a == b)
    {
        return true;
    }

    ADD_FAILURE_AT(file, line) << "check failed: " << a_text << " == " << b_text << "\n  " << a_text << " is "
                               << testing::PrintToString(a) << "\n  " << b_text << " is " << testing::PrintToString(b);
    return false;
}

}  // namespace

void vlibc_test_fail(const char* file, int line, const char* what)
{
    ADD_FAILURE_AT(file, line) << "check failed: " << what;
}

bool vlibc_test_eq_int(const char* file, int line, const char* a_text, const char* b_text, long long a, long long b)
{
    return check_equal(file, line, a_text, b_text, a, b);
}

bool vlibc_test_eq_size(const char* file, int line, const char* a_text, const char* b_text, size_t a, size_t b)
{
    return check_equal(file, line, a_text, b_text, a, b);
}

bool vlibc_test_eq_ptr(const char* file, int line, const char* a_text, const char* b_text, const void* a,
                       const void* b)
{
    return check_equal(file, line, a_text, b_text, a, b);
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);

    // A death test runs in a new process that starts from main, not in a fork of this one: the allocator it tests is
    // in its initial state, and the sanitizer runtimes do not see a fork.
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    return RUN_ALL_TESTS();
}
