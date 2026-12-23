// Part of vlibc, under the Apache License v2.0 with LLVM Exceptions or the Boost Software License 1.0.
// SPDX-License-Identifier: BSL-1.0 OR Apache-2.0 WITH LLVM-exception
//
// The <stdlib.h> tests: each runs a case of stdlib_run.c, which is compiled as C or as C++.  A case that ends the process
// runs in a death test.

#include "stdlib_run.h"

#include <gtest/gtest.h>

#include <csignal>

TEST(stdlib, abort)
{
    EXPECT_EXIT(run_abort(), testing::KilledBySignal(SIGABRT), "");
}

TEST(stdlib, exit)
{
    EXPECT_EXIT(run_exit(), testing::ExitedWithCode(3), "");
}

TEST(stdlib, _Exit)
{
    EXPECT_EXIT(run_Exit(), testing::ExitedWithCode(4), "");
}

TEST(stdlib, malloc)
{
    run_malloc();
}

TEST(stdlib, calloc)
{
    run_calloc();
}

TEST(stdlib, free)
{
    run_free_null();
}

TEST(stdlib, vlibc_malloc)
{
    run_vlibc_malloc();
}

TEST(stdlib, vlibc_calloc)
{
    run_vlibc_calloc();
}

TEST(stdlib, vlibc_realloc)
{
    run_vlibc_realloc();
}

TEST(stdlib, vlibc_aligned_alloc)
{
    run_vlibc_aligned_alloc();
}

TEST(stdlib, vlibc_free)
{
    run_vlibc_free();
}

TEST(stdlib, vlibc_free_sized)
{
    run_vlibc_free_sized();
}

TEST(stdlib, vlibc_free_aligned_sized)
{
    run_vlibc_free_aligned_sized();
}

// The misuse that aborts.
TEST(stdlib, vlibc_free_twice)
{
    EXPECT_EXIT(run_vlibc_free_twice(), testing::KilledBySignal(SIGABRT), "");
}

TEST(stdlib, vlibc_free_sized_wrong)
{
    EXPECT_EXIT(run_vlibc_free_sized_wrong(), testing::KilledBySignal(SIGABRT), "");
}

TEST(stdlib, vlibc_free_aligned_sized_wrong)
{
    EXPECT_EXIT(run_vlibc_free_aligned_sized_wrong(), testing::KilledBySignal(SIGABRT), "");
}

TEST(stdlib, vlibc_free_aligned_sized_wrong_size)
{
    EXPECT_EXIT(run_vlibc_free_aligned_sized_wrong_size(), testing::KilledBySignal(SIGABRT), "");
}

TEST(stdlib, vlibc_free_sized_aligned)
{
    EXPECT_EXIT(run_vlibc_free_sized_aligned(), testing::KilledBySignal(SIGABRT), "");
}

// The allocator releases its lock before it aborts: a SIGABRT handler that allocates ends the program with status 7.
TEST(stdlib, vlibc_abort_handler)
{
    EXPECT_EXIT(run_vlibc_abort_handler(), testing::ExitedWithCode(7), "");
}
