// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// main for every test program, and the C entry point through which the cases report failures (check.h).

#include "check.h"

#include <gtest/gtest.h>

void vlibc_test_fail(const char* file, int line, const char* what)
{
    ADD_FAILURE_AT(file, line) << "check failed: " << what;
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);

    // A death test runs in a new process that starts from main, not in a fork of this one: the allocator it tests is
    // in its initial state, and the sanitizer runtimes do not see a fork.
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    return RUN_ALL_TESTS();
}
