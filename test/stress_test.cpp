// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The allocator under load: each test runs a case of stdlib_stress.c, which is compiled as C or as C++.

#include "stdlib_stress.h"

#include <gtest/gtest.h>

TEST(stdlib, stress)
{
    run_stress();
}

TEST(stdlib, threads)
{
    run_threads();
}
